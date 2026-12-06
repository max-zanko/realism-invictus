#pragma once

#ifndef AI_DEFINES_H
#define AI_DEFINES_H

/********************************************************************************/
/* 	BETTER_BTS_AI_MOD					03/08/10				jdog5000	    */
/* 																			    */
/* 																			    */
/********************************************************************************/
// Could increase this value now that player closness is fixed
#define DEFAULT_PLAYER_CLOSENESS 8

#define AI_DAGGER_THRESHOLD			100  //higher is a lower chance

// Military strategies based on power, war status
#define AI_DEFAULT_STRATEGY             (1 << 0)
#define AI_STRATEGY_DAGGER              (1 << 1)   // Aggressive early game
#define AI_STRATEGY_CRUSH				(1 << 2)   // Convert units to City Attack
#define AI_STRATEGY_ALERT1				(1 << 3)   // Likely attack from neighbor
#define AI_STRATEGY_ALERT2				(1 << 4)   // Seemingly immenient attack from enemy
#define AI_STRATEGY_TURTLE              (1 << 5)   // Defensive shell
#define AI_STRATEGY_LAST_STAND			(1 << 6) 
#define AI_STRATEGY_FINAL_WAR			(1 << 7)
// Military strategies based on analysis of trainable units
#define AI_STRATEGY_GET_BETTER_UNITS	(1 << 8)
#define AI_STRATEGY_FASTMOVERS          (1 << 9)
#define AI_STRATEGY_LAND_BLITZ			(1 << 10)
#define AI_STRATEGY_AIR_BLITZ			(1 << 11)
#define AI_STRATEGY_OWABWNW				(1 << 12)
// Domestic strategies
#define AI_STRATEGY_PRODUCTION          (1 << 13)
#define AI_STRATEGY_MISSIONARY          (1 << 14)
#define AI_STRATEGY_BIG_ESPIONAGE		(1 << 15)
#define AI_STRATEGY_ECONOMY_FOCUS       (1 << 16)  // K-Mod - catch up in tech, at the expensive of military
#define AI_STRATEGY_ESPIONAGE_ECONOMY   (1 << 17)  // K-Mod - run high espionage slider to steal techs at a discount.
// MOD - START - RI - Island Foothold AI
#define AI_STRATEGY_COLONIAL            (1 << 18)  // RI - ocean-capable with unclaimed land to take; go all-in on colonizing it
// MOD - END - RI - Island Foothold AI


// AI victory stages
#define AI_DEFAULT_VICTORY_STRATEGY     (1 << 0)
#define AI_VICTORY_SPACE1				(1 << 1)
#define AI_VICTORY_SPACE2				(1 << 2)
#define AI_VICTORY_SPACE3				(1 << 3)
#define AI_VICTORY_SPACE4				(1 << 4)
#define AI_VICTORY_CONQUEST1			(1 << 5)
#define AI_VICTORY_CONQUEST2			(1 << 6)
#define AI_VICTORY_CONQUEST3			(1 << 7)
#define AI_VICTORY_CONQUEST4			(1 << 8)
#define AI_VICTORY_CULTURE1				(1 << 9)   //religions and wonders
#define AI_VICTORY_CULTURE2				(1 << 10)  //mass culture buildings
#define AI_VICTORY_CULTURE3				(1 << 11)  //culture slider
#define AI_VICTORY_CULTURE4				(1 << 12)
#define AI_VICTORY_DOMINATION1			(1 << 13)
#define AI_VICTORY_DOMINATION2			(1 << 14)
#define AI_VICTORY_DOMINATION3			(1 << 15)
#define AI_VICTORY_DOMINATION4			(1 << 16)
#define AI_VICTORY_DIPLOMACY1			(1 << 17)
#define AI_VICTORY_DIPLOMACY2			(1 << 18)
#define AI_VICTORY_DIPLOMACY3			(1 << 19)
#define AI_VICTORY_DIPLOMACY4			(1 << 20)
/********************************************************************************/
/* 	BETTER_BTS_AI_MOD							END							*/
/********************************************************************************/

#define AI_CITY_ROLE_VALID              (1 <<  1)    //zero is bad
#define AI_CITY_ROLE_BIG_CULTURE        (1 <<  2)    //culture victory, probably
#define AI_CITY_ROLE_BIG_PRODUCTION     (1 <<  3)    //don't build girly NW's
#define AI_CITY_ROLE_BIG_MILITARY       (1 <<  4)    //stick with military stuff
#define AI_CITY_ROLE_SCIENCE            (1 <<  5)    //
#define AI_CITY_ROLE_GOLD               (1 <<  6)    //
#define AI_CITY_ROLE_PRODUCTION         (1 <<  7)    //
#define AI_CITY_ROLE_SPECIALIST         (1 <<  8)    //
#define AI_CITY_ROLE_FISHING            (1 <<  9)    //
#define AI_CITY_ROLE_STAGING            (1 << 10)    //send troops here
#define AI_CITY_ROLE_LICHPIN            (1 << 11)    //this city must not fall

// MOD - START - RI - Island Foothold AI tuning constants
#define AI_ISLAND_FOOTHOLD_ENABLE				(1)		// A/B toggle
#define AI_FOOTHOLD_BASE_DEFENDERS				(2)
#define AI_FOOTHOLD_DEFENDERS_PER_BARB_CITY		(1)
#define AI_FOOTHOLD_CONQUEST_MIN_BARB_CITIES	(3)
#define AI_FOOTHOLD_DEFENDERS_PER_OWN_CITY		(2)
#define AI_FOOTHOLD_BARB_UNITS_PER_DEFENDER		(50)
#define AI_FOOTHOLD_MAX_DEFENDERS				(5)
#define AI_FOOTHOLD_STAGE_THRESHOLD				(5)
#define AI_FOOTHOLD_SIEGE_REINFORCE_MAX_TURNS	(12)
#define AI_BARB_CITY_BORDER_RANGE				(8)
#define AI_COLONIAL_PUSH_PERCENT				(150)
#define AI_COLONIAL_MAX_SETTLER_TRANSPORTS		(4)
#define AI_COLONIAL_TROOPS_PER_ASSAULT_SHIP		(2)
// MOD - START - RI - Siege Requisition: how much siege to ask for, by kind (see CvPlayerAI::AI_siegeWanted)
#define AI_ATTACKERS_PER_RANGED_SIEGE			(3)		// ranged-strike siege (bombard and later) fights, so it scales with the army
#define AI_SIEGE_PER_STACK						(4)		// bombard-only siege (catapult, trebuchet) only brings walls down
#define AI_ATTACKERS_PER_STACK					(16)	// attackers counted as one doomstack for the bombard-only cap
// MOD - END - RI - Siege Requisition
#define AI_COLONIAL_MIN_SITE_VALUE				(800)
#define AI_COLONIAL_MIN_ASSAULT_STACK			(4)
#define AI_COLONIAL_RAZE_DISCOURAGEMENT			(100)
#define AI_COLONIAL_ASSAULT_LIFT				(24)	// keep a comfortable multiple of MIN_ASSAULT_STACK
#define AI_COLONIAL_FRONTIER_BARB_UNITS			(30)
#define AI_COLONIAL_PREY_WAR_VALUE_PERCENT		(300)	// spoils-only multiplier for wars on colonial prey
#define AI_COLONIAL_MIN_FRONTIER_SITES			(3)
// MOD - START - RI - Colonial Stall
#define AI_COLONIAL_STALL_TURNS					(40)	// at 100% victory delay; scaled by game speed
// MOD - END - RI - Colonial Stall
#define AI_COLONIAL_HULL_TECH_VALUE				(60)
// MOD - END - RI - Island Foothold AI tuning constants

// MOD - START - RI - City attack stack composition tuning constants
#define AI_CITY_ATTACK_CAPABLE_PERCENT			(50)
#define AI_CITY_ATTACK_STACK_MIN_CAPABLE_PERCENT	(50)
#define AI_CITY_ASSAULT_LAST_CAPTURER_MIN_ODDS	(80)
// MOD - END - RI - City attack stack composition tuning constants

// MOD - START - RI - Settler Escort tuning constants
#define AI_SETTLER_MIN_ESCORTS					(2)		// defending units a settler leaves its city with
#define AI_SETTLER_ESCORT_PATIENCE				(15)	// settler age (turns) after which one escort will do again
#define AI_SETTLER_DONOR_MIN_GARRISON			(1)		// guard units a city keeps when donating escorts
// MOD - END - RI - Settler Escort tuning constants

// MOD - START - RI - Reef-locked port tuning constants
// A reef-walled port stops building ships once another of the owner's ports on the same
// sea, itself not reef-walled, reaches ENTER percent of its production, and resumes only
// once that alternative falls to EXIT percent or disappears. The gap between the two is
// what stops the decision flip-flopping on ordinary production churn.
#define AI_REEF_MOTHBALL_ENTER_PERCENT			(75)
#define AI_REEF_MOTHBALL_EXIT_PERCENT			(50)
// MOD - END - RI - Reef-locked port tuning constants

#endif // AI_DEFINES_H
