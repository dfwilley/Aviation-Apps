#!/usr/bin/env python3
"""Build the "Hangar Log Data" JSON file from Maintenance Record_be.accdb.

Read-only: uses mdbtools (mdb-export) on a copy of the database.

    python3 make_hangar_data.py <be.accdb> <out.json> [--compare previous.json]
                                [--board "Hangar Board Data.json"] [--tail N721NE]
                                [--fuel fuel.json]

With --compare, prints CHANGED or UNCHANGED (ignoring generatedAt), so a
new file is only written to Dropbox when something in Access changed.

With --board, also writes the Hangar Board's maintenance list: every recurring
item and repeating service bulletin with its next due date or Hobbs time. The
board fetches that file through a private Dropbox link, so save it under the
same name every day (the board warns when the file is more than a week old).

With --fuel (and --board), adds 100LL prices to the board's file for its Fuel
prices page. fuel.json is written by the daily task from AirNav:
    {"checkedAt": "2026-12-02T11:45:00Z",
     "prices": [{"id": "KRYN", "name": "Ryan Field", "fbo": "...", "self": 6.05,
                 "full": 0, "posted": "2026-11-30"}, ...]}
Prices outside $2-$20 a gallon and malformed entries are left out.
"""
import csv
import datetime as dt
import io
import json
import re
import subprocess
import sys

PART_LINK = "f_EFD14865AD3146A4998A6AF6FA3FE4A4_Part"


def table(db, name):
    out = subprocess.run(["mdb-export", db, name], check=True, capture_output=True, text=True).stdout
    return list(csv.DictReader(io.StringIO(out)))


def parse_date(text):
    if not text:
        return None
    for fmt in ("%m/%d/%y", "%m/%d/%Y", "%Y-%m-%d"):
        try:
            return dt.datetime.strptime(text.split()[0], fmt).date()
        except ValueError:
            pass
    return None


def number(text):
    try:
        return float(text)
    except (TypeError, ValueError):
        return None


def clean_entry(text):
    # Some templates were pasted from VBA string code: '." & _ <newline> "Inspected'
    text = re.sub(r'"+\s*&\s*_\s*"+', " ", text)
    text = text.replace('""', '"')
    text = re.sub(r"[ \t]*\r?\n[ \t]*", " ", text)
    text = re.sub(r" {2,}", " ", text).strip()
    # Never carry old compression readings forward: "#1 79/80" -> "#1 [ ]/80"
    text = re.sub(r"(#\d)\s*\d{1,2}\s*/\s*80", r"\1 [ ]/80", text)
    return text


def build(db):
    links = {}
    for row in table(db, PART_LINK):
        links.setdefault(row["_Part"], []).append(int(row["Value"]))

    jobs = []
    recurring = []
    for row in table(db, "Recurring Maintenance"):
        # Every named item goes in the selector list, with or without standard wording.
        if (row.get("Inspection") or "").strip():
            recurring.append({"id": int(row["ID"]), "name": row["Inspection"].strip()})
        entry = (row.get("Logbook Entry") or "").strip()
        if not entry:
            continue
        hours = number(row.get("Logbook Time"))
        jobs.append({
            "recurringId": int(row["ID"]),
            "name": row["Inspection"].strip(),
            "entry": clean_entry(entry),
            "laborHours": round(hours, 2) if hours is not None else None,
            "equipmentIds": sorted(set(links.get(row.get("Part") or "", []))),
        })
    jobs.sort(key=lambda j: j["recurringId"])
    recurring.sort(key=lambda r: r["id"])

    maintainers = [
        {"id": int(r["ID"]), "name": r["Maintainer"].strip(), "ap": r.get("A&P") == "1"}
        for r in table(db, "Maintainers") if r.get("Maintainer")
    ]
    maintainers.sort(key=lambda m: m["id"])

    # The Equipment table, for the app's "Affected equipment" picker.
    # Serial numbers and remarks are left out on purpose.
    equipment = []
    for r in table(db, "Equipment"):
        part = (r.get("Part") or "").strip()
        if not part:
            continue
        detail = " ".join(x for x in ((r.get("Manufacturer") or "").strip(), (r.get("Model") or "").strip()) if x)
        item = {"id": int(r["ID"]), "name": part}
        if detail:
            item["detail"] = detail
        equipment.append(item)
    equipment.sort(key=lambda e: e["id"])

    last = None
    for r in table(db, "Maintenance Log"):
        hobbs, day = number(r.get("Hobbs")), parse_date(r.get("Date"))
        if hobbs is None or day is None:
            continue
        key = (hobbs, day, int(r["ID"]))
        if last is None or key > last:
            last = key
    last_hobbs = None
    if last:
        last_hobbs = {"value": round(last[0], 1), "date": last[1].isoformat(), "logId": last[2]}

    return {
        "schema": 1,
        "generatedAt": dt.datetime.now(dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "source": "Maintenance Record_be.accdb",
        "lastHobbs": last_hobbs,
        "maintainers": maintainers,
        "jobs": jobs,
        "equipment": equipment,
        "recurring": recurring,
    }


def due_from(done, days):
    """Whole-year intervals (365, 730, ...) are calendar months, due at the end of
    the month, like annual and 24-month inspections. Same rule as the board's own
    database import (hangar-board/HangarBoard/web/dbimport.js)."""
    if days % 365 == 0:
        month0 = done.month - 1 + days // 365 * 12 + 1       # the month after the due month
        first_of_next = dt.date(done.year + month0 // 12, month0 % 12 + 1, 1)
        return first_of_next - dt.timedelta(days=1)
    return done + dt.timedelta(days=days)


def optional_table(db, name):
    try:
        return table(db, name)
    except subprocess.CalledProcessError:
        return []


def build_board(db, tail="N721NE"):
    """The Hangar Board's maintenance list. Must stay in step with dbimport.js."""
    best = [0.0, None]

    def see_hobbs(value, day):
        hobbs = number(value)
        if hobbs is not None and hobbs > best[0]:
            best[0], best[1] = hobbs, day

    for r in optional_table(db, "Flight Log"):
        other = (r.get("Tail Number") or "").strip().upper()
        if tail and other and other != tail.upper():
            continue
        see_hobbs(r.get("Hobbs End"), parse_date(r.get("Date")))
    for r in optional_table(db, "Maintenance Log"):
        see_hobbs(r.get("Hobbs"), parse_date(r.get("Date")))

    items = []

    def add(name, hrs, days, done_hobbs, done_date):
        name = (name or "").strip()
        has_h = hrs > 0 and done_hobbs is not None
        has_d = days > 0 and done_date is not None
        if not name or not (has_h or has_d):
            return
        item = {"name": name, "kind": "b" if has_h and has_d else "h" if has_h else "d"}
        if has_h:
            item["dueHours"] = round(done_hobbs + hrs, 1)
            item["warnHours"] = max(2, int(hrs * 0.1 + 0.5))
        if has_d:
            item["dueDate"] = due_from(done_date, int(days)).isoformat()
            item["warnDays"] = 60 if days >= 365 else 14
        items.append(item)

    for r in optional_table(db, "Recurring Maintenance"):
        done_hobbs, done_date = number(r.get("Completed Hobbs")), parse_date(r.get("Completed Date"))
        see_hobbs(r.get("Completed Hobbs"), done_date)
        add(r.get("Inspection"), number(r.get("Hour Interval")) or 0, number(r.get("Time Interval (Days)")) or 0,
            done_hobbs, done_date)
    for r in optional_table(db, "Service Bulletins"):
        done_hobbs, done_date = number(r.get("Compliance Time")), parse_date(r.get("Compliance Date"))
        see_hobbs(r.get("Compliance Time"), done_date)
        hrs = number(r.get("Compliance Interval (Flt Hours)")) or 0
        days = number(r.get("Compliance Interval (Days)")) or 0
        if not hrs and not days:
            continue                                          # one-time bulletin
        add(r.get("SB"), hrs, days, done_hobbs, done_date)

    out = {
        "schema": 1,
        "generatedAt": dt.datetime.now(dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "items": items,
    }
    if best[0] > 0:
        out["hobbs"] = {"value": round(best[0], 1), "date": best[1].isoformat() if best[1] else ""}
    return out


def read_fuel(path):
    """Checked list of 100LL prices for the board, and when they were looked up."""
    with open(path, encoding="utf-8") as f:
        raw = json.load(f)
    prices = raw.get("prices", []) if isinstance(raw, dict) else raw
    checked = raw.get("checkedAt", "") if isinstance(raw, dict) else ""
    out = []
    for p in prices if isinstance(prices, list) else []:
        if not isinstance(p, dict):
            continue
        ident = str(p.get("id", "")).strip().upper()
        if not re.fullmatch(r"[A-Z0-9]{3,4}", ident) or any(o["id"] == ident for o in out):
            continue
        row = {"id": ident}
        for key in ("name", "fbo"):
            text = str(p.get(key) or "").strip()
            if text:
                row[key] = text[:40]
        for key in ("self", "full"):
            value = number(p.get(key))
            if value is not None and 2 <= value <= 20:
                row[key] = round(value, 2)
        posted = str(p.get("posted") or "")[:10]
        if re.fullmatch(r"\d{4}-\d{2}-\d{2}", posted):
            row["posted"] = posted
        if "self" in row or "full" in row:
            out.append(row)
        if len(out) >= 16:
            break
    if not re.fullmatch(r"\d{4}-\d{2}-\d{2}T.*", checked or ""):
        checked = dt.datetime.now(dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    return out, checked


def main(argv):
    if len(argv) < 3:
        sys.exit(__doc__)
    data = build(argv[1])
    with open(argv[2], "w", encoding="utf-8") as f:
        json.dump(data, f, indent=2, ensure_ascii=False)
        f.write("\n")
    if "--compare" in argv:
        prev_path = argv[argv.index("--compare") + 1]
        try:
            with open(prev_path, encoding="utf-8") as f:
                prev = json.load(f)
        except (OSError, ValueError):
            prev = None
        same = prev is not None and {k: v for k, v in prev.items() if k != "generatedAt"} == \
            {k: v for k, v in data.items() if k != "generatedAt"}
        print("UNCHANGED" if same else "CHANGED")
    if "--board" in argv:
        tail = argv[argv.index("--tail") + 1] if "--tail" in argv else "N721NE"
        board = build_board(argv[1], tail)
        if "--fuel" in argv:
            try:
                fuel, checked = read_fuel(argv[argv.index("--fuel") + 1])
            except (OSError, ValueError) as e:
                fuel, checked = [], ""
                print("FUEL unreadable: %s" % e)
            if fuel:
                board["fuel"], board["fuelCheckedAt"] = fuel, checked
            print("FUEL %d airports" % len(fuel))
        with open(argv[argv.index("--board") + 1], "w", encoding="utf-8") as f:
            json.dump(board, f, indent=1, ensure_ascii=False)
            f.write("\n")
        print("BOARD %d items" % len(board["items"]))


if __name__ == "__main__":
    main(sys.argv)
