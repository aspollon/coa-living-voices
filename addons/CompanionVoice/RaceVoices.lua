-- CoA Custom races: which stock voice each one speaks with. The race key is ChrRaces' client file name
-- (UnitRace's second value). The player's own choices (db.raceVoices, AFK Realm's page) win over this table.
local MAP = {
  Goblin = "gnome", Worgen = "human", KulTiran = "human", DarkIronDwarf = "dwarf", DarkIron = "dwarf",
  Vulpera = "gnome", VulperaEsteria = "gnome", Pandaren = "dwarf", HighElf = "bloodelf", VoidElf = "bloodelf",
  Nightborne = "nightelf", Lightforged = "draenei", LightforgedDraenei = "draenei", Eredar = "draenei",
  Broken = "draenei", MagharOrc = "orc", FelOrc = "orc", Highmountain = "tauren", HighmountainTauren = "tauren",
  Taunka = "tauren", ZandalariTroll = "troll", DrakkariTroll = "troll", ForestTroll = "troll", IceTroll = "troll",
  LeperTroll = "troll", Mechagnome = "gnome", Earthen = "dwarf", Tuskarr = "dwarf", Troglodyte = "dwarf",
  Vrykul = "human", ThinHuman = "human", HumanCultist = "human", Skeleton = "undead", NorthrendSkeleton = "undead",
  Naga = "nightelf", Sylvari = "nightelf", Ogre = "orc", Centaur = "tauren", Saberon = "orc", Satyr = "nightelf",
  Dracthyr = "bloodelf", Faceless = "undead", FacelessOne = "undead", Nerubian = "undead", Sporeling = "gnome",
  Grummle = "gnome", Kyrian = "human", Venthyr = "bloodelf", Titan = "dwarf", Qiraji = "undead",
}
-- a name not listed: by what it contains (ZandalariTroll -> troll), else nil (the add-on then speaks as a human)
local PARTS = { { "elf", "bloodelf" }, { "troll", "troll" }, { "orc", "orc" }, { "dwarf", "dwarf" },
                { "gnome", "gnome" }, { "draenei", "draenei" }, { "tauren", "tauren" }, { "undead", "undead" },
                { "skeleton", "undead" }, { "human", "human" } }

CompanionVoiceRaces = {}

function CompanionVoiceRaces.lookup(race, own)
  if own and own[race] then return own[race] end
  if MAP[race] then return MAP[race] end
  local l = race:lower()
  for _, p in ipairs(PARTS) do if l:find(p[1], 1, true) then return p[2] end end
end

-- AFK Realm writes AFKDefaults.lua; a new stamp means its page changed, so its values replace the saved ones once.
-- Settings changed in game afterwards stay until AFK's page changes again.
function CompanionVoiceRaces.applyAFK(db)
  local a = CompanionVoiceAFK
  if type(a) ~= "table" or not a.stamp or db.afkStamp == a.stamp then return end
  for k, v in pairs(a.settings or {}) do db[k] = v end
  for race, voice in pairs(a.raceVoices or {}) do db.raceVoices[race] = voice end
  db.afkStamp = a.stamp
end

-- Spoken Players (sahnetee's voicepack): which of its models each people speaks with, a pitch step in semitones
-- (bigger folk lower), and a subgroup of the model's speakers. Keys are ChrRaces' client file names in lower case,
-- without "Alliance"/"Horde", underscores and trailing digits.
local SPOKEN = {
  human = { "human" }, thinhuman = { "human" }, forgotten = { "human" }, lostone = { "human", -1 }, kyrian = { "human", 1 },
  vrykul = { "human", -3 }, testrace = { "human" },
  kultiran = { "kultiran" }, tuskarr = { "kultiran", -2 },
  dwarf = { "dwarf" }, darkirondwarf = { "darkiron" }, darkiron = { "darkiron" }, troglodyte = { "dwarf", -2 },
  earthen = { "earthen" }, npcearthen = { "earthen" }, titan = { "earthen", -3 }, stormforged = { "earthen", -2 },
  mogu = { "earthen", -3 },
  gnome = { "gnome" }, gnomeundead = { "gnome", -1 }, mechagnome = { "mechagnome" },
  nightelf = { "nightelf" }, nightelfdh = { "nightelf" }, nightborne = { "nightborne" }, naga = { "nightelf", -1 },
  sylvari = { "nightelf", 1 }, satyr = { "nightelf", -3 }, eluneschosen = { "nightelf" }, elunechosen = { "nightelf" },
  haranir = { "nightelf", -1 },
  bloodelf = { "bloodelf" }, highelf = { "bloodelf" }, bloodelfdh = { "bloodelf", 0, "demon_hunter" },
  voidelf = { "voidelf" }, darkfallen = { "bloodelf", -1 }, venthyr = { "bloodelf", -2 }, wretched = { "bloodelf", -2 },
  orc = { "orc" }, maghar = { "orc", 0, "maghar" }, magharorc = { "orc", 0, "maghar" }, felorc = { "orc", -1 },
  ogre = { "orc", -4 }, twoheadedogre = { "orc", -4 }, gnoll = { "orc", 1 }, quillboar = { "orc", 1 },
  moarg = { "orc", -5 }, slimegiant = { "orc", -6 },
  tauren = { "tauren" }, highmountaintauren = { "tauren", 0, "highmountain" }, highmountain = { "tauren", 0, "highmountain" },
  taunka = { "tauren", -1 }, centaur = { "tauren", -1 }, furbolg = { "tauren", 1 }, reforgedfurbolg = { "tauren", 1 },
  troll = { "troll" }, zandalari = { "zandalari" }, zandalaritroll = { "zandalari" }, foresttroll = { "troll" },
  icetroll = { "troll", -1 }, drakkaritroll = { "troll", -1 }, lepertroll = { "troll", 1 }, sethrak = { "zandalari", -2 },
  scourge = { "undead" }, undead = { "undead" }, skeleton = { "undead", -1 }, northrendskeleton = { "undead", -1 },
  lich = { "undead", -3 }, dreadlord = { "undead", -3 }, banshee = { "undead", 1 }, nerubian = { "undead", -2 },
  sureki = { "undead", -1 }, faceless = { "undead", -4 }, facelessone = { "undead", -4 }, qiraji = { "undead", -2 },
  mantid = { "undead", 1 },
  goblin = { "goblin" }, gilgoblin = { "goblin" }, hozen = { "goblin", 1 }, grummle = { "goblin", 2 },
  snagtooth = { "goblin", 1 }, kobold = { "goblin", 2 }, sporeling = { "goblin", 2 }, fungarian = { "goblin", 1 },
  draenei = { "draenei" }, lightforged = { "draenei", 0, "lightforged" }, lightforgeddraenei = { "draenei", 0, "lightforged" },
  broken = { "draenei", -2 }, eredar = { "draenei", -2 }, ethereal = { "draenei", 1 },
  worgen = { "worgen" }, saberon = { "worgen", -1 }, dreamtalon = { "worgen" },
  pandaren = { "pandaren" }, tortollan = { "pandaren", 2 }, jinyu = { "pandaren", 1 },
  vulpera = { "vulpera" }, vulperaesteria = { "vulpera" },
  dracthyr = { "dracthyr" }, drakonid = { "dracthyr", -2 }, drakkin = { "dracthyr" },
  skyborne = { "skyborne" }, harpy = { "skyborne", 1 }, arakkoa = { "skyborne", -1 },
  murloc = { "murloc" },
}
local SPOKEN_PARTS = { { "zandalari", "zandalari" }, { "voidelf", "voidelf" }, { "nightborne", "nightborne" },
  { "darkiron", "darkiron" }, { "mechagnome", "mechagnome" }, { "kultiran", "kultiran" }, { "earthen", "earthen" },
  { "elf", "bloodelf" }, { "troll", "troll" }, { "orc", "orc" }, { "dwarf", "dwarf" }, { "gnome", "gnome" },
  { "draenei", "draenei" }, { "tauren", "tauren" }, { "undead", "undead" }, { "skeleton", "undead" },
  { "goblin", "goblin" }, { "worgen", "worgen" }, { "pandaren", "pandaren" }, { "vulpera", "vulpera" },
  { "drac", "dracthyr" }, { "drak", "dracthyr" }, { "murloc", "murloc" }, { "human", "human" } }

-- the people's model base, pitch step and subgroup; nil for an unknown people
function CompanionVoiceRaces.spoken(race)
  if not race then return nil end
  local k = race:lower():gsub("alliance", ""):gsub("horde", ""):gsub("[^%a]", "")
  local e = SPOKEN[k] or (k:sub(-1) == "a" and SPOKEN[k:sub(1, -2)])
  if e then return e[1], e[2] or 0, e[3] end
  for _, p in ipairs(SPOKEN_PARTS) do if k:find(p[1], 1, true) then return p[2], 0 end end
end

-- a model the voicepack may lack (the setup installs only the chosen races): its nearest kin
CompanionVoiceRaces.SPOKEN_KIN = { darkiron = "dwarf", earthen = "dwarf", kultiran = "human", zandalari = "troll",
  mechagnome = "gnome", voidelf = "bloodelf", nightborne = "nightelf", skyborne = "nightelf", vulpera = "goblin",
  dracthyr = "bloodelf", pandaren = "dwarf", worgen = "human", goblin = "gnome", murloc = "goblin", dwarf = "human",
  gnome = "human", bloodelf = "nightelf", nightelf = "human", draenei = "nightelf", orc = "human", troll = "orc",
  tauren = "orc", undead = "human" }
