// Explain This Airplane: the content.
// Every "fact" is copied from the N721NE Pilot's Operating Handbook (POH) and carries
// the POH section it came from plus the short source text ("src") it was checked against.
// test.js fails if a number in a fact is not in its source text, or if a fact has no section.
// "plain" is the passenger explanation (Claude's wording, not POH text).
// When the POH changes, update SOURCE and the affected facts, then run: node test.js

window.SOURCE = {
  doc: "N721NE Pilot's Operating Handbook",
  rev: "Revision 1.11",
  date: "November 23, 2026"
};

window.TOPICS = [
  {k: "meet",    n: "Meet the airplane",        icon: "✈"},
  {k: "aboard",  n: "Getting in and out",       icon: "⇡"},
  {k: "hands",   n: "Please don't touch",       icon: "✋"},
  {k: "sounds",  n: "Sounds and sensations",    icon: "♪"},
  {k: "backups", n: "Built-in backups",         icon: "⇄"},
  {k: "fuel",    n: "Fuel and how far",         icon: "⛽"},
  {k: "speed",   n: "How fast, how short",      icon: "➚"},
  {k: "comfort", n: "Comfort and bags",         icon: "☀"},
  {k: "safety",  n: "Safety gear and weather",  icon: "⛨"}
];

window.CARDS = [
 // ---------------- Meet the airplane
 {id: "what", t: "meet", title: "What kind of airplane is this?",
  plain: "N721NE is a Van's RV-14: a small, two-seat airplane that Dale built himself. You sit side by side, like in a car. It is made mostly of aluminum, and it has a small wheel under the tail instead of under the nose, which is why it sits nose-high on the ground.",
  facts: [
   {s: "1.1", f: "Two-place tail-dragger with side by side seating.", src: "The RV-14 is a two-place tail-dragger aircraft ... The cockpit features side by side seating with a rear baggage compartment."},
   {s: "1.1", f: "Built primarily of alclad aluminum with flush rivets.", src: "The aircraft is primarily constructed of alclad aluminum using flush rivets to the maximum extent possible."},
   {s: "Title page", f: "Built by Dale Willey, February 2016 through May 2024.", src: "Constructed by: Dale Willey ... Construction: Feb 2016 through May 2024"}
  ],
  words: [["Tail-dragger", "An airplane with its small third wheel under the tail. Also called a tailwheel airplane."]]},

 {id: "experimental", t: "meet", title: "Why is there an \"Experimental\" sign?",
  plain: "Airplanes that people build themselves are certificated by the FAA in their own category, called Experimental Amateur-Built. The airplane's paperwork requires a sign that every passenger can see, so you know it was not built in a factory to the same rules as a Cessna or a Piper. It is a legal notice, not a sign that anything is being tested on your flight.",
  facts: [
   {s: "2.11", f: "Placard in view of occupants: \"PASSENGER WARNING: THIS AIRCRAFT IS AMATEUR BUILT AND DOES NOT COMPLY WITH FEDERAL SAFETY REGULATIONS FOR STANDARD AIRCRAFT.\"", src: "In view of occupants: PASSENGER WARNING: THIS AIRCRAFT IS AMATEUR BUILT AND DOES NOT COMPLY WITH FEDERAL SAFETY REGULATIONS FOR STANDARD AIRCRAFT."},
   {s: "2.11", f: "\"EXPERIMENTAL\" placard in view from the entrance.", src: "In view from entrance (FAR 45.23(b)): EXPERIMENTAL"}
  ],
  words: [["Placard", "A required label or sign in the airplane."]]},

 {id: "size", t: "meet", title: "How big is it?",
  plain: "The wings are 27 feet from tip to tip and the airplane is about 21 feet long, so it would fit in a big two-car garage with the wings removed, but not with them on. Empty, it weighs about 1,250 pounds, which is lighter than most small cars.",
  facts: [
   {s: "1.4", f: "Wing span 27 feet; length 21 feet 1 inch; height 5 feet 11.75 inches.", src: "Wing Span 27' ... Length 21' 1\" ... Height 5' 11.75\""},
   {s: "1.4", f: "Empty weight 1,247 lbs; gross (maximum) weight 2,050 lbs.", src: "Empty Weight 1,247 lbs. Gross Weight 2,050 lbs."}
  ]},

 {id: "strong", t: "meet", title: "How strong is it?",
  plain: "The airplane is built to handle far more force than you will ever feel on a normal flight. A \"G\" is the push you feel in a turn or a dip; 1 G is ordinary gravity. Even a steep, 60-degree turn is only 2 G. The airplane is rated for 4.4 G in normal flying, and 6 G when it is light enough to be flown as an aerobatic airplane.",
  facts: [
   {s: "2.8", f: "Utility category: +4.4 G and -1.76 G.", src: "Utility Category Positive Load Limit Negative Load Limit +4.4 G -1.76 G"},
   {s: "2.8", f: "Aerobatic category: +6.0 G and -3.0 G.", src: "Aerobatic Category Positive Load Limit Negative Load Limit +6.0 G -3.0 G"},
   {s: "2.7", f: "When flown in the aerobatic category, the baggage area must be empty.", src: "When operating in the aerobatic category the baggage area must be empty."}
  ],
  words: [["G (G-force)", "How heavy you feel compared with sitting still. 2 G means you feel twice your weight for a moment."]]},

 // ---------------- Getting in and out
 {id: "canopy", t: "aboard", title: "There are no doors",
  plain: "You get in from a step, and the whole clear canopy tips up like a lid. Dale will show you where to put your feet and hands, and where not to (some parts of the airplane are thin metal or fiberglass). Getting out is the same in reverse.",
  facts: [
   {s: "1.1", f: "Entry to the cockpit is by a step and a large tip-up canopy.", src: "Entry to the cockpit is provided by a step and large tip-up canopy."},
   {s: "8.1", f: "Wing tips, tail tips, cowling, gear fairings and canopy fairing are fiberglass.", src: "The tips of the wings and tail surfaces as well as cowling, landing gear fairings, empennage fairings and canopy fairing are fabricated from fiberglass."}
  ],
  words: [["Canopy", "The clear bubble over the cockpit."], ["Fairing", "A smooth cover that streamlines a part of the airplane."]]},

 {id: "harness", t: "aboard", title: "Your seat belt",
  plain: "Each seat has a five-point harness, like a race car: two shoulder straps, two lap straps and one strap between the legs, all meeting at one round buckle in the middle. It releases all at once with the buckle's turning (cam) action. Have Dale show you the release before the engine starts, and try it yourself once.",
  facts: [
   {s: "8.14", f: "Both seats have Crow 5-point harnesses with a cam-type lock and release.", src: "Both seats are equipped with Crow 5 point harnesses with a cam-type lock/release mechanism."}
  ]},

 {id: "jettison", t: "aboard", title: "The canopy release handle",
  plain: "There is a pull handle on the panel that lets the canopy go in an emergency. It is not for normal opening. Dale will point it out so you know where it is, and so you never use it as a handhold.",
  facts: [
   {s: "8.11", f: "Emergency canopy jettison pull handle on the instrument panel.", src: "Additional items on the panel include: ... Emergency canopy jettison pull handle."}
  ],
  words: [["Jettison", "To release and throw something off on purpose."]]},

 // ---------------- Please don't touch
 {id: "stick", t: "hands", title: "The stick in front of you works",
  plain: "Your side has its own control stick and rudder pedals, and they move together with Dale's. If your knee, a bag or a phone rests against the stick, it moves the airplane. Keep the area around the stick clear and your feet flat on the floor, off the pedals, unless Dale asks otherwise.",
  facts: [
   {s: "8.6", f: "Dual controls are fitted.", src: "Dual controls are fitted."},
   {s: "8.12", f: "Both control sticks function identically.", src: "Both control sticks function identically."},
   {s: "8.12", f: "Buttons on both stick grips work the trim and flaps.", src: "Pitch trim ... controlled by a hat switch on both control stick grips. ... Flaps are ... controlled by ... a switch located on both stick grips."}
  ]},

 {id: "brakes", t: "hands", title: "The tops of the pedals are brakes",
  plain: "Pressing the top of either pedal on your side works the brake on that wheel. On the ground that can turn the airplane or stop it suddenly, so keep your feet back on the floor.",
  facts: [
   {s: "8.5", f: "Toe brakes are on both the pilot and copilot rudder pedals.", src: "The braking system consists of toe brakes attached to both the pilot and copilot side rudder pedals operating two brake master cylinders."}
  ]},

 {id: "tunnel", t: "hands", title: "The console between the seats",
  plain: "The raised hump between the seats holds the fuel selector and a row of circuit breakers for the engine's fuel injection and ignition. Please don't rest a hand, a drink or a bag on it. The fuel selector has a knob you must lift to turn it to OFF, so it cannot be bumped off by accident.",
  facts: [
   {s: "8.7", f: "Fuel selector valve on the center tunnel between the seats; a knob must be lifted to select OFF.", src: "the fuel selector valve which is located on the center tunnel between the pilot and copilot positions ... A knob on the valve handle must be lifted to change the selection to or from the \"OFF\" position."},
   {s: "8.9", f: "Circuit breakers for the fuel pumps, ignition, injection and engine computers are on the center tunnel.", src: "The panel is located on the center tunnel between the pilot and co-pilot seats. Circuit breakers for each of the two fuel pumps, both ignition coil packs and an injection system breaker, and electronic control units are provided."}
  ],
  words: [["Circuit breaker", "A safety switch that pops out to cut power if a wire draws too much current."]]},

 // ---------------- Sounds and sensations
 {id: "loud", t: "sounds", title: "Why it's loud, and why you wear a headset",
  plain: "The engine has no muffler, so it is loud. Your headset protects your hearing and plugs into the intercom, so you and Dale can talk normally and hear the radio.",
  facts: [
   {s: "8.2", f: "The exhaust system is all stainless steel with no muffler.", src: "The exhaust system is all stainless steel with no muffler."},
   {s: "8.11", f: "PS Engineering PMA-8000BT intercom system.", src: "PS Engineering PMA-8000BT intercom system."},
   {s: "1.6", f: "Lycoming YIO-390-EXP10 engine: four cylinders, 210 HP, 2,700 RPM maximum.", src: "Model YIO-390-EXP10 ... Rated Horsepower 210 HP Rated Speed 2,700 RPM ... Four-cylinder, direct drive, horizontally opposed, air cooled"}
  ],
  words: [["Intercom", "The headset system that lets the people in the airplane talk to each other."]]},

 {id: "prop", t: "sounds", title: "The engine note changes",
  plain: "The propeller changes the angle of its blades by itself, a little like the gears on a bicycle. When Dale moves the propeller control after takeoff or before landing, the pitch of the engine sound changes. That is normal.",
  facts: [
   {s: "8.3", f: "Two-blade, constant-speed propeller; blade angle is moved by engine oil pressure.", src: "The engine drives a two-blade constant speed, non-counterweighted propeller. ... Oil pressure opposes the spring and centrifugal twisting moment to move the blades to a high blade angle"}
  ],
  words: [["Constant-speed propeller", "A propeller that changes its blade angle on its own to hold the engine speed the pilot sets."]]},

 {id: "flaps", t: "sounds", title: "Whirring motors",
  plain: "The flaps (panels on the back of the wings) and the trim are moved by small electric motors, so you may hear a whir and feel the airplane rise or settle a little when they move. The flaps come down for landing so the airplane can fly slower.",
  facts: [
   {s: "8.6", f: "Flaps and pitch and roll trim are electric.", src: "Pitch trim is by a single tab on the left elevator actuated by an electric servo ... Roll trim is provided by an electric servo ... Flaps are operated electrically"},
   {s: "1.1", f: "Flaps go from -3 degrees (reflex) to 40 degrees down.", src: "Flap positions range from a -3° \"reflex\" position ... to a maximum deflection of 40° relative to the upper wing surface."}
  ],
  words: [["Flaps", "Panels on the back edge of the wing that lower for landing so the airplane can fly slower."], ["Trim", "A small adjustment that takes pressure off the stick so the airplane holds its attitude by itself."]]},

 {id: "ground", t: "sounds", title: "On the ground",
  plain: "With the nose sitting high, Dale can't see straight ahead while taxiing, so he may weave gently from side to side to look past the nose. The tailwheel steers with the rudder pedals. The ride on the ground can feel bumpier than in the air.",
  facts: [
   {s: "8.4", f: "Tailwheel landing gear; the tailwheel steers with the rudder pedals and can swivel freely past its steering limits.", src: "The landing gear is a tail-dragger configuration with steel landing gear legs. The tail-wheel is steerable using rudder pedals and can free caster beyond the steering limits."}
  ]},

 {id: "lights", t: "sounds", title: "Flashing lights and colored lights",
  plain: "Above about 92 mph the landing lights flash back and forth (\"wig-wag\") so other pilots can see the airplane. Inside, a light strip under the glareshield can glow red, blue, green or white, which is nice on a night flight.",
  facts: [
   {s: "8.16", f: "Landing lights wig-wag automatically when on and above 80 KIAS (adjustable).", src: "The VP-X Pro will automatically provide a landing light Wig-Wag function if the landing lights have been turned on and the airspeed exceeds 80 KIAS."},
   {s: "8.14", f: "4-color LED strip (red, blue, green, white) under the aft glareshield, with a dimmer.", src: "A 4 color PWM LED strip on the bottom of the aft glareshield ... Each color, red, blue, green, and white is controlled by selecting the appropriate toggle switch and adjusting the dimmer knob"}
  ],
  words: [["Glareshield", "The top edge of the instrument panel that keeps sun glare off the screens."]]},

 // ---------------- Built-in backups
 {id: "fuelpumps", t: "backups", title: "Two fuel pumps",
  plain: "The engine is fed by electric fuel pumps, and there are two of them. Only one runs at a time. If fuel pressure drops, the system switches to the other pump by itself, without Dale doing anything.",
  facts: [
   {s: "8.7", f: "Two electric fuel pumps; one runs at a time, and the alternate starts automatically if fuel pressure drops below 26 PSI.", src: "Only one pump is operable at any one time with the electronic fuel injection system automatically activating the alternate pump should fuel pressure drop below 26 PSI."}
  ]},

 {id: "ignition", t: "backups", title: "Two engine computers",
  plain: "The engine's spark and fuel are run by electronics, and there are two control computers. Dale has switches to choose between them if one ever acts up.",
  facts: [
   {s: "1.1", f: "Redundant electronic fuel injection control modules.", src: "Engine mixture control is provided via a panel mounted controller using redundant electronic fuel injection control modules to vary the fuel trim."},
   {s: "8.11", f: "Panel switches include Ignition Select and ECU Select.", src: "Switches: ... Ignition Select · ECU Select"}
  ],
  words: [["ECU", "Engine control unit: the small computer that runs the fuel injection."]]},

 {id: "power", t: "backups", title: "Electricity: belts and suspenders",
  plain: "The airplane has two engine-driven power makers (a main alternator and a backup generator that is always on), two main batteries, and a separate backup battery. A box called the bus manager makes sure the engine's electronics always get power first. If Dale ever turns on Emergency Power, it sets aside everything else to keep the engine running, and the backup battery powers some of the instruments.",
  facts: [
   {s: "8.8", f: "Two batteries (EarthX ETX-900 and ETX-680C), a 60-amp main alternator, a 30-amp backup generator that is on at all times, and an EarthX EBBS 8 Ah backup battery.", src: "The electrical system consists of an EarthX ETX-900 battery (Battery 1), an EarthX ETX-680C battery (Battery 2), a Plane Power AL12-EI60 14 Volt, 60 Ampere main alternator ... a Monkworkz MZ-30L 14 Volt, 30 Ampere backup generator, an EarthX EBBS 8 Ah backup battery ... it is on at all times and charges Battery 2."},
   {s: "8.8", f: "The bus manager ensures power to the engine's fuel injection and ignition at all times.", src: "The essential bus is dedicated to providing electric power to the engine fuel injection and ignition system. The bus manager functions to ensure reliable power is delivered to the essential bus at all times."},
   {s: "8.8", f: "The EMERGENCY POWER switch puts the system in emergency mode and turns on the EBBS backup battery.", src: "This emergency mode is selected by moving the EMERGENCY POWER switch on the panel to the ON position. Activating this switch will also activate the EarthX EBBS backup battery to provide backup power to some avionics."}
  ],
  words: [["Alternator / generator", "Engine-driven parts that make electricity, like the alternator in a car."]]},

 {id: "screen", t: "backups", title: "A backup screen with its own battery",
  plain: "Besides the two big screens, there is a small backup display. It has its own battery, so even if all other power were lost it would keep showing which way is up, the heading, the speed and the altitude.",
  facts: [
   {s: "8.11", f: "Two 12.1-inch GRT EFIS displays and a GRT Mini-X backup EFIS with an internal battery.", src: "Two each 12.1\" Grand Rapids Technologies EFIS displays. ... GRT Mini-X backup EFIS with internal battery."},
   {s: "8.8", f: "The Mini-X's internal battery provides attitude, heading and air data for up to 30 minutes.", src: "In the event of complete power loss to avionics the GRT Mini-X EFIS has an internal battery which will continue to provide attitude, heading, and pitot-static information for up to 30 minutes."}
  ],
  words: [["EFIS", "Electronic flight instrument system: the screens that show speed, altitude, direction and engine data."]]},

 // ---------------- Fuel and how far
 {id: "tanks", t: "fuel", title: "Where the fuel is",
  plain: "The fuel is in the wings, in two tanks of a little over 25 gallons each. Dale picks which tank feeds the engine and switches between them during the flight to keep the wings balanced. Before the first flight of the day he drains a little fuel from each tank to check for water.",
  facts: [
   {s: "8.7", f: "Two 25.4-gallon wing tanks; 50.8 gallons total, 50.7 usable.", src: "Fuel is stored in two 25.4 U.S. gallon tanks ... Fuel Capacity 50.8 U.S. gallons Usable Fuel 50.7 U.S. gallons"},
   {s: "8.7", f: "Fuel selector chooses the left or right tank, or OFF.", src: "The fuel selector handle turns a 3-position valve to permit fuel transfer from either the left or right tank to the engine."},
   {s: "8.7", f: "Fuel drains are opened before the first flight of the day and after each refueling to check for sediment and water.", src: "Fuel drains are fitted to the lowest point of each tank and should be opened prior to the first flight of the day and after each refueling to check for sediment and water."},
   {s: "1.8", f: "Fuel grade: 100LL.", src: "Minimum Grade 100LL octane"}
  ],
  words: [["100LL", "Aviation gasoline (\"avgas\"), dyed blue. LL means low lead."]]},

 {id: "range", t: "fuel", title: "How far can we go?",
  plain: "On full tanks the book says about 900 to 1,050 miles, depending on weight and power. Real trips are planned shorter, because the FAA requires a pilot to land with fuel left over, and comfort stops come first anyway.",
  facts: [
   {s: "1.5", f: "Range at gross weight: 911 statute miles at 75% power, 1,033 statute miles at 55% power (8,000 ft).", src: "Range – Gross Weight Range (75% @ 8,000 ft) Range (55% @ 8,000 ft) 911 SM 1,033 SM"},
   {s: "1.5", f: "Range at light weight: 920 statute miles at 75% power, 1,050 statute miles at 55% power (8,000 ft).", src: "Range – Light Weight Range (75% @ 8,000 ft) Range (55% @ 8,000 ft) 920 SM 1,050 SM"}
  ],
  words: [["Statute mile", "An ordinary mile, as on a car's odometer (5,280 feet)."], ["Nautical mile", "The mile pilots use: about 1.15 ordinary miles."]]},

 // ---------------- How fast, how short
 {id: "cruise", t: "speed", title: "How fast does it go?",
  plain: "In cruise the airspeed reads about 155 to 178 knots, which is roughly 180 to 205 miles an hour, and the real speed over the ground is higher than that up at altitude. The book's top speed is 187 to 189 knots, about 215 mph.",
  facts: [
   {s: "1.5", f: "Cruise at 75% power, 8,000 ft: 176 KIAS at gross weight, 178 KIAS light.", src: "Speed – Gross Weight Top Cruise (75% @ 8,000 ft) ... 187 KIAS 176 KIAS ... Speed – Light Weight ... 189 KIAS 178 KIAS"},
   {s: "1.5", f: "Cruise at 55% power, 8,000 ft: 155 KIAS at gross weight, 158 KIAS light.", src: "Cruise (55% @ 8,000 ft) ... 158 KIAS ... 155 KIAS"},
   {s: "1.5", f: "Top speed: 187 KIAS at gross weight, 189 KIAS light.", src: "Top ... 189 KIAS ... 187 KIAS"}
  ],
  words: [["Knot", "One nautical mile per hour, about 1.15 miles per hour."], ["KIAS", "Knots indicated airspeed: the speed shown on the airspeed display. Up high it reads lower than the true speed because the air is thinner."]]},

 {id: "takeoff", t: "speed", title: "Short takeoffs and landings",
  plain: "The airplane needs very little runway: roughly the length of a football field to take off and to land. It climbs fast too: 1,680 to 2,050 feet a minute, about a third of a mile straight up every minute.",
  facts: [
   {s: "1.5", f: "Takeoff distance: 225 ft light, 375 ft at gross weight.", src: "Ground Performance – Light Weight Takeoff Distance Landing Distance 225 ft 330 ft ... Gross Weight ... 375 ft 340 ft"},
   {s: "1.5", f: "Landing distance: 330 ft light, 340 ft at gross weight.", src: "Landing Distance 225 ft 330 ft ... 375 ft 340 ft"},
   {s: "1.5", f: "Rate of climb: 2,050 ft/min light, 1,680 ft/min at gross weight.", src: "Rate of Climb ... 2,050 ft/min ... 1,680 ft/min"}
  ]},

 {id: "slow", t: "speed", title: "How slow can it fly?",
  plain: "With the flaps down the wing keeps flying down to about 47 to 51 knots (54 to 59 mph). On the way in to land Dale flies a bit faster than that, around 61 to 66 knots (70 to 76 mph) with full flaps, so there is always a safety margin.",
  facts: [
   {s: "6.1", f: "Stall, flaps 40°: 47 KIAS at 1,715 lbs, 51 KIAS at 2,050 lbs.", src: "Flap Position -3° 15° 25° 40° ... Stall 1,715 lbs 47 KIAS 2,050 lbs 62 KIAS 51 KIAS"},
   {s: "6.1", f: "Approach (1.3 × stall), flaps 40°: 61 KIAS at 1,715 lbs, 66 KIAS at 2,050 lbs.", src: "Flap Position -3° 15° 25° 40° ... Approach 1.3xVS 1,715 lbs 61 KIAS 2,050 lbs 81 KIAS 66 KIAS"}
  ],
  words: [["Stall", "When the wing is flying too slowly to hold the airplane up. It has nothing to do with the engine stopping."]]},

 {id: "glide", t: "speed", title: "What if the engine stopped?",
  plain: "An airplane does not fall when the engine stops; it becomes a glider. Dale would hold the best gliding speed, about 84 knots (97 mph), and pick a place to land. Pilots practice this. Engine failures are rare, and this engine has the backups described in \"Built-in backups.\"",
  facts: [
   {s: "2.2", f: "Best glide speed: 84 KIAS.", src: "VGL Best Glide 84"}
  ],
  words: [["Best glide speed", "The speed at which the airplane glides the farthest without power."]]},

 // ---------------- Comfort and bags
 {id: "heat", t: "comfort", title: "Heat and fresh air",
  plain: "Warm air comes out at your feet, and there are adjustable round vents under each side of the panel for fresh air. The canopy is like a greenhouse in the sun, so dress in layers: it can be warm on the ground and cool up high.",
  facts: [
   {s: "8.13", f: "Cabin heat is ducted to the pilot and copilot foot wells.", src: "The heated air is ducted through the firewall for each seat to the foot well of the pilot and copilot stations."},
   {s: "8.13", f: "Fresh air from two side inlets feeds eyeball vents under the left and right sides of the panel.", src: "Ventilation air is supplied from two NACA inlets located on the sides of the fuselage ... The associated air is fed to eyeball vents under the left and right sides of the instrument panel."},
   {s: "8.11", f: "Panel switch for canopy defrost and avionics cooling.", src: "Canopy defrost/avionics cooling switch"}
  ]},

 {id: "bags", t: "comfort", title: "How much can I bring?",
  plain: "The bag space is behind the seats. Soft bags work best because the opening is wide but short. Dale will weigh the bags and add them up with the people and the fuel before the flight; that is a normal part of every flight, not a judgment.",
  facts: [
   {s: "1.11", f: "Baggage limit 100 lbs; opening 38.5 inches wide by 19.25 inches high; volume 12+ cubic feet.", src: "Maximum Baggage Compartment Weight 100 lbs ... Entry Width 38.5\" Entry Height 19.25\" Volume 12+ cubic feet"},
   {s: "8.15", f: "Heavy or pointed loads should sit on boards to spread the weight on the floor.", src: "Baggage or loads that might place significant pressure on the floor should be supported with wood boards to help distribute the weight over a larger area."}
  ]},

 {id: "weight", t: "comfort", title: "Why weight matters",
  plain: "Everything on board has to add up to no more than 2,050 pounds. The empty airplane is 1,247 pounds, which leaves about 800 pounds for both people, the fuel and the bags. Full tanks are roughly 300 pounds of that (avgas weighs about 6 pounds a gallon), leaving about 500 pounds for two people and bags. Dale works out the exact numbers, and the balance point, before each flight.",
  calc: "Calculation, not from the POH: 2,050 − 1,247 = 803 lbs. Full fuel 50.8 gal × 6 lb/gal (standard avgas weight) ≈ 305 lbs, leaving about 498 lbs.",
  facts: [
   {s: "2.5", f: "Maximum takeoff weight 2,050 lbs; empty weight 1,247 lbs.", src: "Maximum Takeoff Weight 2,050 lbs ... Empty Weight 1,247 lbs"},
   {s: "2.6", f: "Center of gravity must be 82.08 to 88.24 inches aft of the datum (utility category).", src: "Utility 18% – 29% of wing chord 82.08\" – 88.24\" aft of datum"}
  ],
  words: [["Center of gravity (CG)", "The balance point. If it is too far forward or back, the airplane is harder to control."]]},

 // ---------------- Safety gear and weather
 {id: "elt", t: "safety", title: "The emergency beacon",
  plain: "The airplane carries an emergency locator transmitter. After a hard impact it sends a distress signal so searchers can find the airplane. It can also be switched on from the panel.",
  facts: [
   {s: "8.11", f: "ACK E-04 emergency locator transmitter (ELT), with a remote control switch on the panel.", src: "ACK E-04 emergency locator transmitter (ELT). ... ELT remote control switch."}
  ],
  words: [["ELT", "Emergency locator transmitter: a beacon that calls for help after a crash."]]},

 {id: "adsb", t: "safety", title: "Seeing other airplanes",
  plain: "A small box called ADS-B tells air traffic control and other airplanes where we are, and shows Dale nearby traffic and weather on the screens. You can help too: if you see another airplane, point and say where it is, like a clock (\"traffic at 2 o'clock\" means ahead and to the right).",
  facts: [
   {s: "8.11", f: "uAvionix echoUAT ADS-B transceiver and Garmin GTX-330ES transponder.", src: "Garmin GTX-330ES transponder. ... uAvionix echoUAT ADS-B transceiver."},
   {s: "8.11", f: "Two radios: Garmin SL-30 Nav/Com and Icom A210 Com.", src: "Garmin SL-30 Nav/Com transceiver. · Icom A210 Com transceiver."}
  ],
  words: [["ADS-B", "A system that broadcasts the airplane's GPS position to controllers and other airplanes, and receives traffic and weather."], ["Transponder", "A radio that answers air traffic control radar with the airplane's code and altitude."]]},

 {id: "weather", t: "safety", title: "What weather can it fly in?",
  plain: "N721NE is equipped to fly in clouds on instruments, day or night, but it must never fly into icing. Whether a particular day is a good day is Dale's call, and \"let's go tomorrow\" is always a good answer.",
  facts: [
   {s: "2.9", f: "Approved for Day VFR, Night VFR, Day IFR, Night IFR; non-icing.", src: "The airplane is approved for the following operations when equipped in accordance with FAR 91: Day VFR, Night VFR, Day IFR, Night IFR, Non-Icing."},
   {s: "8.10", f: "Heated pitot tube.", src: "The pitot tube is heated (when activated by the switch labeled \"Pitot Heat\" on the top left of the panel)."}
  ],
  words: [["VFR / IFR", "Visual flight rules (flying by looking outside) and instrument flight rules (flying by the instruments, in or near clouds)."], ["Pitot tube", "The small tube under the left wing that measures airspeed."]]},

 {id: "autopilot", t: "safety", title: "The autopilot",
  plain: "The airplane has an autopilot that can hold the heading and altitude, which lets Dale relax a little on longer flights and talk with you.",
  facts: [
   {s: "8.11", f: "GRT autopilot (roll and pitch servos) controlled through the EFIS.", src: "GRT autopilot (roll and pitch servos) controlled through the EFIS."}
  ]}
];

// Short passenger briefing (Claude's wording, built from the cards above).
window.BRIEFING = [
 "Get in only from the step, where Dale shows you. There are no doors; the canopy tips up.",
 "Buckle the 5-point harness and have Dale show you the release. Try it once.",
 "Know where the canopy release handle is. It is for emergencies only; never use it as a handhold.",
 "Keep knees, bags and phones clear of the stick in front of you. It moves the airplane.",
 "Keep feet flat on the floor, off the pedals. The tops of the pedals are brakes.",
 "Nothing on the console between the seats: it holds the fuel selector and engine circuit breakers.",
 "Wear the headset. The engine has no muffler.",
 "Point out any airplane you see, like a clock: \"traffic, 2 o'clock.\"",
 "Speak up any time you're uncomfortable, too warm or too cold. Dale would rather know."
];
