class EDoorOpener extends EGameplayObject
	abstract
	native;

var() array<Actor>		TriggeredObjects;
var	  array<EBaseDoor>	LinkedActors;


native(2020) final function TriggerLinkedActors( Pawn PawnInstigator );

cpptext
{
	virtual void CheckForErrors();
#ifndef RETAIL
	virtual void RenderDebug(FLevelSceneNode* SceneNode, FRenderInterface* RI);
#endif
	void LinkActor( AEBaseDoor *linkedActor );
	AEDoorOpener* GetLinkedOpener( AEDoorOpener *opener, const INT idx=0 );
	void ToggleInteraction( UBOOL b );
	void TriggerLinkedActors( APawn *pawn );
	void TriggerObjects( APawn *pawn, const UBOOL &b );
	virtual void AssignedTo( AEBaseDoor *door ){};
	virtual void DoorClosed();
}

defaultproperties
{
    bDamageable=false
}