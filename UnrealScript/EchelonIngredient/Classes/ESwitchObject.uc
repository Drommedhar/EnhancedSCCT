class ESwitchObject extends EGameplayObject
	native;

enum eSwitchObjectState
{
	SWOBJ_On,
	SWOBJ_Off,
	SWOBJ_Malfunction,
	SWOBJ_Destructed,
};

var() Array<Actor>	TriggeredObjects;		// All Objects to be triggered by switch
var() bool			TriggerOnlyOnce;

var eSwitchObjectState	eState;
var Pawn			mEventInstigator;


native(1045) final function TriggerAll();
native(1046) final function MalfunctionAll();

auto state() s_On
{
	function BeginState()
	{
		eState = SWOBJ_On;
		// For alarm stuff
		if( AIZone != None && mEventInstigator != None )
			AIZone.StartAlarm(mEventInstigator.Controller.Pawn,self.Location);

		TriggerAll();

		PlaySound( AttackTurnOn, SLOT_SFX );
		if ( bStaticMasking )
			AddSoundRequest(TurnOnEvent, SLOT_SFX, AttackDelay, GetdBValueFromIntensity(MaskingIntensity), true  );
		else
			AddSoundRequest(TurnOnEvent, SLOT_SFX, AttackDelay);

		SwitchState = true;

		if ( TurnOnEvent == None ) //To make sure the ambient sound doesn't restart...
			bOff = false;
	}

	function Trigger( Actor Other, Pawn EventInstigator, optional Name EventID )
	{
		local float Delay;

		Super.Trigger(Other, EventInstigator, EventID);

		if( EventID != '' && EventID != 'Deactivate' && EventID != 'Toggle' )
			return;

		// If trigger only once, destroy interaction
		if( TriggerOnlyOnce )
			ResetInteraction();

		mEventInstigator = EventInstigator;
		GotoState('s_Off');
	}
}

state() s_Off
{
	Ignores Malfunction;

	function BeginState()
	{
		eState = SWOBJ_Off;
		TriggerAll();

		FlushRequests();

		if ( TurnOffEvent != None )
			PlaySound( TurnOffEvent, SLOT_SFX );
		else
			PlaySound( AmbientStopSound, SLOT_SFX);

		PlaySound( MaskingStopLoopSound );
		bInAmbientRange = false;
		PlayMasking = false;
		bOff = true;
		SwitchState = false;
	}

	function Trigger( Actor Other, Pawn EventInstigator, optional Name EventID )
	{
		Super.Trigger(Other, EventInstigator, EventID);

		if( EventID != '' && EventID != 'Activate' && EventID != 'Toggle' )
			return;

		mEventInstigator = EventInstigator;
		GotoState('s_On');
	}
}

state s_Malfunctioning
{
	function BeginState()
	{
		Super.BeginState();
		eState = SWOBJ_Malfunction;
		TriggerAll();
	}
	function SendInMalfunction()
	{
		Super.SendInMalfunction();
		MalfunctionAll();
	}
	function ReturnFromMalfunctionning()
	{
		GotoState('s_On');
	}
}

state s_Destructed
{
	function BeginState()
	{
		eState = SWOBJ_Destructed;
		TriggerAll();
		Super.BeginState();
	}
}

cpptext
{
	// AActor
	PROTECTABLE_FUNCTION virtual void PostBeginPlay();
	virtual void CheckForErrors();
	virtual void PostLoad();
	virtual void PostPropEditChange(FName ChangedProp);
#ifndef RETAIL
	virtual void RenderDebug(FLevelSceneNode* SceneNode, FRenderInterface* RI);
#endif

	virtual void SetMalfunctionning( UBOOL bOn );
	virtual void SetPower( UBOOL bOn, APawn *pawnInstigator );
	virtual void TriggerAll();
	virtual void MalfunctionAll();
	virtual void LinkedChangedActor(TArray<AActor*> &LinkedChangedActor, UBOOL bRemovingFromList);
	virtual AActor* GetFirstTriggeredObject();
	void SynchObjectState();
}

defaultproperties
{
    bEEVActive=true
    bElectricObject=true
    bDamageable=false
    InitialState="s_On"
    InteractionClass=Class'EchelonIngredient.ETriggerInteraction'
}