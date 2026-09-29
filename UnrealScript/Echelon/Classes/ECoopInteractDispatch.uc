class ECoopInteractDispatch extends EInteractObject
	native;

var ECoopInteractVolume CoopVolume;
var ECoopInteractObject	InteractionObject;
var bool dispatched;

native(2508) final function SpawnInteraction(int action, ECoopPlayerController instigator);

function PostBeginPlay()
{
	Super.PostBeginPlay();

	SetCollisionSize(0, 0);
}

function string	GetDescription()
{
	local bool initAction;
	local ECoopPlayerController peerEPC;

	peerEPC = ECoopPlayerController(EPlayerController(InteractionPlayerController).GetPeerEPC());

	if( (peerEPC.InteractionDispatcher != None) && (peerEPC.InteractionDispatcher.InteractionObject != None) )
		initAction = false;
	else
		initAction = true;

	switch(CoopVolume.CoopInteraction)
	{
		case DualRappellingUpStart: 
		case DualRappellingUpFinish: 
				if(!initAction)
				{
					if(!peerEPC.InteractionDispatcher.InteractionObject.IsA('ECoopRplBtmInit'))
						initAction = true;
				}
				if(initAction)
					return Localize("Interaction", "InitRappelling", "Localization\\HUD");
				else
					return Localize("Interaction", "CompleteRappelling", "Localization\\HUD");
				break;
		case HangoverWithRope: 
				if(!initAction)
				{
					if(!peerEPC.InteractionDispatcher.InteractionObject.IsA('ECoopHackRope'))
						initAction = true;
				}

				if(initAction)
					return Localize("Interaction", "InitHangover", "Localization\\HUD");
				else
					return Localize("Interaction", "CompleteHangover", "Localization\\HUD");
				break;
		case ClimbOnTeammateShoulders:
				if(!initAction)
				{
					if(!peerEPC.InteractionDispatcher.InteractionObject.IsA('ECoopTeammateShoulders'))
						initAction = true;
				}

				if(initAction)
					return Localize("Interaction", "InitClimbShoulder", "Localization\\HUD");
				else
					return Localize("Interaction", "CompleteClimbShoulder", "Localization\\HUD");
				break;
	}
}

function ShutdownInteraction()
{
	local ECoopPlayerController peerEPC;

	// gracefully shut down pending interaction
	dispatched = false;
	if(InteractionObject != None)
	{
		// look if peer has the same interaction in his dispatcher; if yes, clean-it
		peerEPC = ECoopPlayerController(EPlayerController(Owner).GetPeerEPC());
		if( (peerEPC.InteractionDispatcher != None) && (peerEPC.InteractionDispatcher.InteractionObject == InteractionObject) )
		{
			log("Clean-up peer interaction dispatcher first");
			peerEPC.InteractionDispatcher.dispatched = false;
			peerEPC.InteractionDispatcher.InteractionObject = None;
		}

		InteractionObject.PostInteract(PlayerController(Owner));
		InteractionObject.Destroy();
		InteractionObject = None;
	}
}

cpptext
{
	virtual UBOOL IsAvailable();
	virtual void InitInteract( AController *instigator, BYTE actionIdx );
	void SpawnInteraction(_CoopInteraction action, AECoopPlayerController *instigator);
}

defaultproperties
{
    iPriority=4000
    bExclusive=false
    bCoopInteract=true
    bDirectional=true
}