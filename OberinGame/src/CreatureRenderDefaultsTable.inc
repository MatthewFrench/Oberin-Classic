/*
 * Shared creature render defaults used by both runtime creature setup and
 * isolated harness setup to prevent metadata drift (bmp/color/graphicsIndex).
 *
 * Consumers must define CR_RENDER_DEFAULT(type, name, bmp, color, directional, graphicsIndex, randomSound, attackSound).
 */
    // Initialise the creatures that exist
    // Humans
    CR_RENDER_DEFAULT(kHuman, (char *)"Human", 0, kNoCreatureColor, false, 0, 0, 0);
    CR_RENDER_DEFAULT(kNPCHuman, (char *)"Human Male", 0, kNoCreatureColor, false, 0, 0, 0);
    CR_RENDER_DEFAULT(kNPCHumanFemale, (char *)"Human Female", 0, kNoCreatureColor, false, 0, 0, 0);
    
    // Shelters
    CR_RENDER_DEFAULT(kBrigandShelter1, (char *)"Brigand Shelter SW", 0, kNoCreatureColor, false, 0, 0, 0);
    CR_RENDER_DEFAULT(kBrigandShelter2, (char *)"Brigand Shelter S", 0, kNoCreatureColor, false, 0, 0, 0);
    CR_RENDER_DEFAULT(kBrigandShelter3, (char *)"Brigand Shelter W", 0, kNoCreatureColor, false, 0, 0, 0);
    
    // Elementals
    CR_RENDER_DEFAULT(kAirElemental, (char *)"Air Elemental", 0, kNoCreatureColor, false, 0, 0, 0);
    CR_RENDER_DEFAULT(kWaterElemental, (char *)"Water Elemental", 0, kWaterElementalColor, false, 0, 0, 0);
    CR_RENDER_DEFAULT(kFireElemental, (char *)"Fire Elemental", 0, kFireElementalColor, false, 0, 0, 0);
    CR_RENDER_DEFAULT(kPoisonElemental, (char *)"Poison Elemental", 0, kPoisonElementalColor, false, 0, 0, 0);
    CR_RENDER_DEFAULT(kEarthElemental, (char *)"Earth Elemental", 0, kBrownWolfColor, false, 0, 0, 0);
    
    // Slug type beasts
    CR_RENDER_DEFAULT(kSludgeBeast, (char *)"Sludge Beast", 0, kForestDragonColor, true, 1, 0, kSlugAttack);
    CR_RENDER_DEFAULT(kRustBeast, (char *)"Rust Beast", 0, kRedDragonColor, true, 1, 0, kSlugAttack);
    CR_RENDER_DEFAULT(kPoisonBeast, (char *)"Poison Beast", 0, kBlackWolfColor, true, 1, 0, kSlugAttack);
    
    // Serpents
    CR_RENDER_DEFAULT(kSeaSerpent, (char *)"Sea Serpent", 2, kNoCreatureColor, true, 1, 0, kSerpentAttackSnd);
    CR_RENDER_DEFAULT(kPhaseSerpent, (char *)"Phase Serpent", 2, kBlackDragonColor, true, 1, 0, kSerpentAttackSnd);
    
    // Undead
    CR_RENDER_DEFAULT(kSkeleton, (char *)"Skeleton", 0, kNoCreatureColor, true, 1, 0, 0);
    CR_RENDER_DEFAULT(kSkeletonArcher, (char *)"Skeleton Archer", 5, kNoCreatureColor, true, 1, 0, kArrowSnd);
    CR_RENDER_DEFAULT(kZombie, (char *)"Zombie", 2, kNoCreatureColor, true, 1, kZombieSnd, kZombieAttackSnd);
    CR_RENDER_DEFAULT(kBoneMage, (char *)"Bone Mage", 0, kNoCreatureColor, true, 1, 0, 0);
    CR_RENDER_DEFAULT(kLich, (char *)"Lich", 4, kNoCreatureColor, true, 1, kLichLaughSnd, 0);
    CR_RENDER_DEFAULT(kHellMage, (char *)"Hell Mage", 0, kRedDragonColor, true, 1, 0, 0);
    CR_RENDER_DEFAULT(kWraith, (char *)"Wraith", 5, kNoCreatureColor, true, 1, 0, 0);
    
    // Humanoids
    CR_RENDER_DEFAULT(kDwarf, (char *)"Dwarf", 3, kNoCreatureColor, true, 1, 0, 0);
    
    // Wolves
    CR_RENDER_DEFAULT(kGreyWolf, (char *)"Grey Wolf", 0, kNoCreatureColor, true, 1, kWolfHowl, kWolfAttack);
    CR_RENDER_DEFAULT(kBrownWolf, (char *)"Brown Wolf", 0, kBrownWolfColor, true, 1, kWolfHowl, kWolfAttack);
    CR_RENDER_DEFAULT(kBlackWolf, (char *)"Black Wolf", 0, kBlackWolfColor, true, 1, kWolfHowl, kWolfAttack);
    
    // Dogs
    CR_RENDER_DEFAULT(kGreyDog, (char *)"Grey Dog", 0, kNoCreatureColor, true, 1, 0, kWolfAttack);
    CR_RENDER_DEFAULT(kBrownDog, (char *)"Brown Dog", 0, kBrownWolfColor, true, 1, 0, kWolfAttack);
    CR_RENDER_DEFAULT(kBlackDog, (char *)"Black Dog", 0, kBlackWolfColor, true, 1, 0, kWolfAttack);
    
    // Dragons
    CR_RENDER_DEFAULT(kBlackDragon, (char *)"Black Dragon", 0, kBlackDragonColor, true, 1, kDragonGrowl, kDragonAttack);
    CR_RENDER_DEFAULT(kAbyssDragon, (char *)"Abyss Dragon", 0, kAbyssDragonColor, true, 1, kDragonGrowl, kDragonAttack);
    CR_RENDER_DEFAULT(kRedDragon, (char *)"Red Dragon", 0, kRedDragonColor, true, 1, kDragonGrowl, kDragonAttack);
    CR_RENDER_DEFAULT(kIceDragon, (char *)"Ice Dragon", 0, kIceDragonColor, true, 1, kDragonGrowl, kDragonAttack);
    CR_RENDER_DEFAULT(kForestDragon, (char *)"Forest Dragon", 0, kForestDragonColor, true, 1, kDragonGrowl, kDragonAttack);
    CR_RENDER_DEFAULT(kSandDragon, (char *)"Sand Dragon", 0, kSandSpiderColor, true, 1, kDragonGrowl, kDragonAttack);
    
    // Ancient Dragons
    CR_RENDER_DEFAULT(kBlackDragonAncient, (char *)"Ancient Black Dragon", 4, kBlackDragonColor, true, 1, kDragonGrowl, kDragonAttack);
    CR_RENDER_DEFAULT(kRedDragonAncient, (char *)"Ancient Red Dragon", 4, kRedDragonColor, true, 1, kDragonGrowl, kDragonAttack);
    CR_RENDER_DEFAULT(kIceDragonAncient, (char *)"Ancient Ice Dragon", 4, kIceDragonColor, true, 1, kDragonGrowl, kDragonAttack);
    CR_RENDER_DEFAULT(kForestDragonAncient, (char *)"Ancient Forest Dragon", 4, kForestDragonColor, true, 1, kDragonGrowl, kDragonAttack);
    
    // Dracos
    CR_RENDER_DEFAULT(kBlackDraco, (char *)"Black Draco", 3, kBlackDragonColor, true, 1, kDracoGrowlSnd, kDracoAttackSnd);
    CR_RENDER_DEFAULT(kRedDraco, (char *)"Red Draco", 3, kRedDragonColor, true, 1, kDracoGrowlSnd, kDracoAttackSnd);
    CR_RENDER_DEFAULT(kIceDraco, (char *)"Ice Draco", 3, kIceDragonColor, true, 1, kDracoGrowlSnd, kDracoAttackSnd);
    CR_RENDER_DEFAULT(kForestDraco, (char *)"Forest Draco", 3, kForestDragonColor, true, 1, kDracoGrowlSnd, kDracoAttackSnd);
    CR_RENDER_DEFAULT(kSandDraco, (char *)"Sand Draco", 3, kSandSpiderColor, true, 1, kDracoGrowlSnd, kDracoAttackSnd);
    
    // Spiders
    CR_RENDER_DEFAULT(kGiantSpider, (char *)"Giant Spider", 1, kNoCreatureColor, true, 1, 0, kSpiderAttackSnd);
    CR_RENDER_DEFAULT(kFrostSpider, (char *)"Frost Spider", 1, kIceDragonColor, true, 1, 0, kSpiderAttackSnd);
    CR_RENDER_DEFAULT(kSandSpider, (char *)"Sand Spider", 1, kSandSpiderColor, true, 1, 0, kSpiderAttackSnd);
    CR_RENDER_DEFAULT(kLavaSpider, (char *)"Lava Spider", 1, kRedDragonColor, true, 1, 0, kSpiderAttackSnd);
    
    // Ants
    CR_RENDER_DEFAULT(kGiantAnt, (char *)"Giant Ant", 1, kNoCreatureColor, true, 1, 0, kAntAttackSnd);
    CR_RENDER_DEFAULT(kWorkerAnt, (char *)"Worker Ant", 1, kNoCreatureColor, true, 1, 0, kAntAttackSnd);
    CR_RENDER_DEFAULT(kWarriorAnt, (char *)"Warrior Ant", 1, kNoCreatureColor, true, 1, 0, kAntAttackSnd);
    CR_RENDER_DEFAULT(kForagerAnt, (char *)"Forager Ant", 1, kNoCreatureColor, true, 1, 0, kAntAttackSnd);
    CR_RENDER_DEFAULT(kQueenAnt, (char *)"Queen Ant", 3, kNoCreatureColor, true, 1, 0, kQueenAntAttackSnd);
    
    // Golems
    CR_RENDER_DEFAULT(kStoneGolem, (char *)"Stone Golem", 4, kNoCreatureColor, true, 1, 0, kGolemAttackSnd);
    CR_RENDER_DEFAULT(kIceGolem, (char *)"Ice Golem", 4, kIceDragonColor, true, 1, 0, kGolemAttackSnd);
    CR_RENDER_DEFAULT(kMagmaGolem, (char *)"Magma Golem", 4, kRedDragonColor, true, 1, 0, kGolemAttackSnd);
    CR_RENDER_DEFAULT(kSandGolem, (char *)"Sand Golem", 4, kSandSpiderColor, true, 1, 0, kGolemAttackSnd);
    
    // Bears
    CR_RENDER_DEFAULT(kBlackBear, (char *)"Black Bear", 1, kBlackDragonColor, true, 1, 0, kBearAttackSnd);
    CR_RENDER_DEFAULT(kBrownBear, (char *)"Brown Bear", 1, kBrownWolfColor, true, 1, 0, kBearAttackSnd);
    
    // Cats
    CR_RENDER_DEFAULT(kBlackCat, (char *)"Black Cat", 5, kBlackWolfColor, true, 1, kCatMeowSnd, kCatAttackSnd);
    CR_RENDER_DEFAULT(kBrownCat, (char *)"Brown Cat", 5, kBrownWolfColor, true, 1, kCatMeowSnd, kCatAttackSnd);
    CR_RENDER_DEFAULT(kGreyCat, (char *)"Grey Cat", 5, kNoCreatureColor, true, 1, kCatMeowSnd, kCatAttackSnd);
    CR_RENDER_DEFAULT(kCalicoCat, (char *)"Grey Cat", 5, kNoCreatureColor, true, 1, kCatMeowSnd, kCatAttackSnd);
    
    // Creatures
    CR_RENDER_DEFAULT(kBracken, (char *)"Bracken", 0, kNoCreatureColor, false, 0, 0, 0);
    CR_RENDER_DEFAULT(kGaper, (char *)"Gaper", 0, kNoCreatureColor, true, 1, 0, 0);
    CR_RENDER_DEFAULT(kSeaTurtle, (char *)"Sea Turtle", 0, kNoCreatureColor, true, 1, 0, 0);
    CR_RENDER_DEFAULT(kLizardMan, (char *)"Lizard Man", 0, kNoCreatureColor, true, 1, kLizardSnd, kLizardSnd);
    CR_RENDER_DEFAULT(kLizardShaman, (char *)"Lizard Shaman", 0, kNoCreatureColor, true, 1, kLizardSnd, kLizardSnd);
    CR_RENDER_DEFAULT(kHellHound, (char *)"Hell Hound", 0, kNoCreatureColor, true, 1, 0, kWolfAttack);
    CR_RENDER_DEFAULT(kBlinkHound, (char *)"Blink Hound", 3, kNoCreatureColor, true, 1, 0, kBlinkHoundAttack);
    CR_RENDER_DEFAULT(kGooey, (char *)"Gooey", 3, kNoCreatureColor, true, 1, 0, kGooeyAttack);
    CR_RENDER_DEFAULT(kSheep, (char *)"Sheep", 0, kNoCreatureColor, true, 1, kSheepSound, kSheepAttack);
    CR_RENDER_DEFAULT(kGiantScorpion, (char *)"Giant Scorpion", 0, kNoCreatureColor, true, 1, 0, 0);
    CR_RENDER_DEFAULT(kHarpie, (char *)"Harpie", 0, kNoCreatureColor, true, 1, 0, kHarpieAttack);
    CR_RENDER_DEFAULT(kGiantRat, (char *)"Giant Rat", 0, kNoCreatureColor, true, 1, kRatSqueak, kRatAttack);
    CR_RENDER_DEFAULT(kGiant, (char *)"Giant", 2, kNoCreatureColor, true, 1, kGiantSnd, kBluntAttackSnd);
    // creatureInfo[kGiant].blunt                                       = kBluntAttackSnd;
    CR_RENDER_DEFAULT(kHillGiant, (char *)"Hill Giant", 2, kNoCreatureColor, true, 1, kGiantSnd, kBluntAttackSnd);
    CR_RENDER_DEFAULT(kFrostGiant, (char *)"Frost Giant", 2, kNoCreatureColor, true, 1, kGiantSnd, kBluntAttackSnd);
    CR_RENDER_DEFAULT(kCentaur, (char *)"Centaur", 2, kNoCreatureColor, true, 1, 0, kBluntAttackSnd);
    // creatureInfo[kCentaur].blunt                                     = kBluntAttackSnd;
    CR_RENDER_DEFAULT(kElderCentaur, (char *)"Elder Centaur", 2, kNoCreatureColor, true, 1, 0, kBluntAttackSnd);
    CR_RENDER_DEFAULT(kTroll, (char *)"Troll", 1, kNoCreatureColor, true, 1, kTrollSnd, 0);
    CR_RENDER_DEFAULT(kForestTroll, (char *)"Forest Troll", 1, kNoCreatureColor, true, 1, kTrollSnd, 0);
    CR_RENDER_DEFAULT(kGiantSnail, (char *)"Giant Snail", 1, kNoCreatureColor, true, 1, 0, kSnailAttackSnd);
    CR_RENDER_DEFAULT(kGiantSnake, (char *)"Giant Snake", 3, kNoCreatureColor, true, 1, kSnakeSnd, kSnakeAttackSnd);
    CR_RENDER_DEFAULT(kGiantBat, (char *)"Giant Bat", 1, kNoCreatureColor, true, 1, 0, kBatAttackSnd);
    CR_RENDER_DEFAULT(kTusker, (char *)"Tusker", 3, kNoCreatureColor, true, 1, 0, kTuskerAttackSnd);
    CR_RENDER_DEFAULT(kLion, (char *)"Lion", 4, kNoCreatureColor, true, 1, 0, kLionAttackSnd);
    CR_RENDER_DEFAULT(kPixie, (char *)"Pixie", 3, kNoCreatureColor, true, 1, kPixieAttackSnd, kPixieAttackSnd);
    CR_RENDER_DEFAULT(kShark, (char *)"Shark", 1, kNoCreatureColor, true, 1, 0, kSharkAttackSnd);
    
    // Spirit panda
    CR_RENDER_DEFAULT(kSpiritAnimalPanda, (char *)"SpiritAnimalPanda", 5, kNoCreatureColor, true, 1, 0, kBearAttackSnd);
    
    // New creatures
    CR_RENDER_DEFAULT(kStormElemental, (char *)"Storm Elemental", 0, kStormElementalColor, false, 0, 0, 0);
    CR_RENDER_DEFAULT(kZephyr, (char *)"Zephyr", 0, kZephyrColor, false, 0, 0, 0);
    CR_RENDER_DEFAULT(kNightHarpie, (char *)"Night Harpie", 6, kNoCreatureColor, true, 1, 0, kHarpieAttack);
    CR_RENDER_DEFAULT(kAncientBracken, (char *)"Ancient Bracken", 7, kAncientBrackenColor, false, 0, 0, 0);
    CR_RENDER_DEFAULT(kSylph, (char *)"Sylph", 3, kSylphColor, true, 1, kPixieAttackSnd, kPixieAttackSnd);
    
