//=============================================================================
// (E)chelon (E)nums
//		UC file kept in Engine package to store any enums we need to find
//		globally in the Echelon package.
//		
//		Enums must be referred to with class identifier, e.g.:
//			EchelonEnums.SOUND_SawSomething;
//
//		Easier than placing an enum in a base Actor class .. 
//		but I have no idea if there are performance issues.
//
//=============================================================================


class EchelonEnums extends Object
	native;


// GOAL enums ..
enum GoalStatus 
{
	GS_Executing, 
	GS_Complete, 
	GS_Failure,
};

enum eTransmissionType
{
	TR_NONE,
	TR_HEADQUARTER,
	TR_CONVERSATION,
	TR_INTERROGATION,
	TR_GNOME
};

// FSchelling, for Secondary Viewport
enum eSVMode
{
	SV_CLOSE,
	SV_CONVERSATION,
	SV_KEYPAD,
	SV_CAMERA,
	SV_SNIPER,
	SV_IDLE
};

enum eKEY_BIND
{
    KEY_NONE,
    KEY_MOVE_UP,
    KEY_MOVE_DOWN,
    KEY_MOVE_LEFT,
    KEY_MOVE_RIGHT,
    KEY_LOOK_UP,
    KEY_LOOK_DOWN,    
    KEY_LOOK_LEFT,
    KEY_LOOK_RIGHT,
    KEY_INTERACTION,
    KEY_SCOPE,
    KEY_JUMP,
    KEY_DUCK,
    KEY_FIRE,
    KEY_ALT_FIRE,
    KEY_CHANGE_ROF,
    KEY_QUICK,
    KEY_MENU,
    KEY_RESETCAMERA,
	KEY_WORLDINTERACT,
	KEY_SWITCHROF,
	KEY_BACK,
};
