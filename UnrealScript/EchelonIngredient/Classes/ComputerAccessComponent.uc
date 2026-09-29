class ComputerAccessComponent extends Object
	hideCategories(Object)
	editInLineNew
	NoUniqueName
	abstract
	native;

enum eCMPOBJObjective
{
	eCMPOBJ_None,			// Will use default access string
	eCMPOBJ_PrimaryObj,		// Will use OBJECTIVE + auto read icon
	eCMPOBJ_OtherObj,		// Will use OBJECTIVE and no auto read icon
};

var(Pattern)	Actor.stPatternEvent	PatternEvent;
var(Access)		string					AccessName;

var(Access)		eCMPOBJObjective		eObjective;
var				bool					bObjective;
var				string					CompType;
var				Actor					Owner;
var             bool                    m_bAccessed;


cpptext
{
	virtual void PostLoad();
	virtual void SetLocalization();
	virtual UBOOL Access( AEPlayerController *epc );
	virtual UBOOL Exit( AEPlayerController *epc );
	virtual void CheckForErrors( AActor *owner, INT i );
}

