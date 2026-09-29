//=============================================================================
// EGoal
//		Information representing Goal used by EAIControllers
//=============================================================================


class EGoal extends Object
	NoUniqueName
	native;

var	GoalType	eType;

var	EGoal		Next;					// pointer to next goal in list
var Name		GoalID;
var Name		TransKey;
var	byte		Priority;			
var	Vector		Location;		
var	Vector		Focus;	
var	Vector		FocusB;
var	Vector		FocusC;	
var	Vector		Direction;		
var	Actor		Target;	
var	Actor		TargetB;		
var	Name		Tag;
var	Name		TagB;
var	Name		TagC;
var	Name		TagD;
var Name		TagE;
var Name		TagF;
var	Name		Anim;
var	Name		AnimB;
var	float		fValue;			
var	float		fValueB;
var float		fValueC;
var float		fValueD;
var float		fValueE;
var float		fValueF;
var int			Index;
var int			IndexB;
var int			IndexC;		
var int			IndexD;
var	bool		bFlag;
var	bool		bFlagA;
var	bool		bFlagB;
var	bool		bFlagC;
var	bool		bFlagD;
var	bool		bFlagE;
var	bool		bFlagF;
var bool		bFlagG;
var	bool		bFlagH;
var bool		bFlagI;
var bool		bFlagJ;
var bool		bFlagK;
var bool		bFlagL;
var	bool		bFlagM;
var bool		bFlagN;
var bool		bFlagO;
var	bool		bInitialized;
var bool		bDontReinitializeGoal;
var bool		bCompleted;
var int			m_iIDNumber;
var Name		FromScriptedPattern;

var	MoveFlags	MoveFlag;		
var	MoveFlags	WaitFlag;

var	EchelonEnums.GoalStatus	Status;

//---------------------------------------------------[Frederic Blais]-----
// 
// Description
//		Clears / Re-initalizes a Goal by resetting its data
// 
//------------------------------------------------------------------------

event Clear()
{
	Location=vect(0,0,0);		
	Focus=vect(0,0,0);			
	Direction=vect(0,0,0);		
	Target=None;	
	TargetB=None;		
	Tag='';			
	Anim='';
	AnimB='';
	fValue=0.0f;			
	fValueB=0.0f;			
	bFlag=false;
	bFlagB=false;
	bFlagC=false;
	MoveFlag=MOVE_NotSpecified;		
	WaitFlag=MOVE_NotSpecified;
	bInitialized=false;		
}
