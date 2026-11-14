//=============================================================================
// EGoalList
//
//		Maintains list of Goals for an EAIController.
//		Extends Actor so we can display debug information.
//=============================================================================


class EGoalList extends object
	native;

var		EGoal					pHead;
var		name					NAME_DefaultReact;
var		name					IDTransitionName;
var		LevelInfo				Level;
var		EAIController			m_pOwner;

native(1325) final function Reset(optional bool bResetAll);
native(1326) final function PopDefault();
native(2300) final function String ToStringLong();
native(2327) final function String ToString();


//-------------------------------------[Frederic Blais - 23 Apr 2001]-----
//
// Description
//		Accessor for currently active goal in list (the head).
//		Is this really necessary?
//
//------------------------------------------------------------------------
event EGoal GetCurrent()
{
	return pHead;
}



//---------------------------------------[Frederic Blais - 23 Apr 2001]-----
//
// Description
//		Uses ShowDebug exec statement to show info for current
//		ViewTarget
//
// Input
//		Canvas :
//		YL : distance between lines
//		YPos : current y position
//
//------------------------------------------------------------------------
function DisplayDebug(Canvas Canvas, out float YL, out float YPos)
{
}

cpptext
{
	UEGoalList();
	UEGoalList( ULevel *L, AEAIController* pOwner );
    void    ResetReactions();
    void    ResetList(UBOOL bKeepReactions=true, FName NameID=NAME_None, UBOOL bKeepLowerPriority=false, INT MinPriority=1e10);
    void    Insert( UEGoal* G );
    void    ReplaceDefaultGoal(UEGoal *G);
    void    PopDefault();
    void    Pop();
    FString ToStringLong();
    FString ToString();
    void    GetDefaultGoalLocation(FVector& vLoc, const AEchelonLevelInfo* poLevelInfo) const;
	void	AbsolutelyResetGoal(FName GoalID, GoalType eType, FName AnimName);
	void	ResetScriptedPatternGoals(FName ScriptedPatternName);
private:
    const UEGoal* GetDefaultGoal() const;
	void	DisplayGoalList();
	void	ResetAll();

}

defaultproperties
{
    NAME_DefaultReact="NAME_DefaultReact"
    IDTransitionName="IDTransition"
}