class ECraneController extends EGameplayObject
	native;

#exec OBJ LOAD FILE=..\Sounds\Coop_ChemB_Sfx.uax

enum eCraneState
{
	CRNSTATE_Idle,
	CRNSTATE_InUse,
};

var()	EGameplayObject		CraneBeam,
							CraneArm,
							CraneClaw;
var		EGameplayObject		Chains;
var()	ECruiseMissile		CruiseMissile;
var()	EVolumeTrigger		DetectionVolume;

var()(Offset) float			RailHalfLength,
							BeamHalfLength,
							CableLengthMin,
							CableLengthMax;
var()(MovementSpeed) float	BeamMovementSpeed,
							ArmMovementSpeed,
							ClawMovementSpeed;

var	EPlayerController		User;
var	ECraneControllerStick	Stick;
var	eCraneState				eState;
var	vector					BeamInitialLocation;
var	bool					bAutoPositionning;
var	StaticMesh				ChainMesh;

var() bool					bSimulateAlain;

function Trigger( Actor Other, Pawn PawnInstigator, optional name EventID )
{
	Super.Trigger(Other, PawnInstigator, EventID);
	if( Other == DetectionVolume && !bAutoPositionning )
		bAutoPositionning = true;
}

event PlayRail( bool bPlay )
{
	if( bPlay )
	{
		if( !CraneBeam.IsPlaying(Sound'Coop_ChemB_Sfx.Play_Sfx_C03_Crn_HrzMvBig') )
		{
			CraneBeam.PlaySound(Sound'Coop_ChemB_Sfx.Play_Sfx_C03_Crn_HrzMvBig_St', SLOT_SFX);
			CraneBeam.PlaySound(Sound'Coop_ChemB_Sfx.Play_Sfx_C03_Crn_HrzMvBig', SLOT_SFX);
		}
	}
	else if( CraneBeam.IsPlaying(Sound'Coop_ChemB_Sfx.Play_Sfx_C03_Crn_HrzMvBig') )
		CraneBeam.PlaySound(Sound'Coop_ChemB_Sfx.SNG_Sfx_C03_Crn_HrzMvBig', SLOT_SFX);
}

event PlayLilRail( bool bPlay )
{
	if( bPlay )
	{
		if( !CraneArm.IsPlaying(Sound'Coop_ChemB_Sfx.Play_Sfx_C03_Crn_HrzMv') )
		{
			CraneArm.PlaySound(Sound'Coop_ChemB_Sfx.Play_Sfx_C03_Crn_HrzMv_St', SLOT_SFX);
			CraneArm.PlaySound(Sound'Coop_ChemB_Sfx.Play_Sfx_C03_Crn_HrzMv', SLOT_SFX);
		}
	}
	else if( CraneArm.IsPlaying(Sound'Coop_ChemB_Sfx.Play_Sfx_C03_Crn_HrzMv') )
		CraneArm.PlaySound(Sound'Coop_ChemB_Sfx.SNG_Sfx_C03_Crn_HrzMv', SLOT_SFX);
}

event PlayClaw( bool bPlay )
{
	if( bPlay )
	{
		if( !CraneClaw.IsPlaying(Sound'Coop_ChemB_Sfx.Play_Sfx_C03_Crn_VrtMv') )
		{
			CraneClaw.PlaySound(Sound'Coop_ChemB_Sfx.Play_Sfx_C03_Crn_HrzMvBig_St', SLOT_SFX);
			CraneClaw.PlaySound(Sound'Coop_ChemB_Sfx.Play_Sfx_C03_Crn_VrtMv', SLOT_SFX);
		}
	}
	else if( CraneClaw.IsPlaying(Sound'Coop_ChemB_Sfx.Play_Sfx_C03_Crn_VrtMv') )
		CraneClaw.PlaySound(Sound'Coop_ChemB_Sfx.SNG_Sfx_C03_Crn_VrtMv', SLOT_SFX);
}

event SetDefaults()
{
	if(ChainMesh == None)
		ChainMesh = StaticMesh(DynamicLoadObject("03_ChemBunker_obj.Structure_INT.Crane_Chain_CHB", class'StaticMesh'));
}

cpptext
{
	virtual void PostBeginPlay();
	virtual void PostScriptDestroyed();
	virtual UBOOL Tick( FLOAT DeltaTime, enum ELevelTick TickType );
	virtual void RefreshAllParts();
	virtual UBOOL CollectStaticMeshes(TArray<UStaticMesh*> &, const FZoneBits *_zonebits);
}

defaultproperties
{
    RailHalfLength=265.000000
    BeamHalfLength=360.000000
    CableLengthMin=75.000000
    CableLengthMax=400.000000
    BeamMovementSpeed=100.000000
    ArmMovementSpeed=100.000000
    ClawMovementSpeed=50.000000
    BeamInitialLocation=(X=0.000000,Y=0.000000,Z=0.000000)
    ColFlagPlayer=ECF_Block
    InteractionClass=Class'EchelonIngredient.ECraneInteraction'
}
