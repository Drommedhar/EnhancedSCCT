class ECruiseMissile extends EGameplayObject
	native;

enum eMissileState
{
	CMIS_Closed,
	CMIS_Opening,
	CMIS_Opened,
	CMIS_Closing,
	CMIS_Exploding,
	CMIS_ExtractingTube,
};

// Internal vars
var sPartInfo				HeadInfo, TubeInfo;
var EGameplayObject			Head;
var EGameplayObjectPickup	Tube;
var EKeyPad					Keypad;

var ECruiseMissileHead		MissileHeadA, MissileHeadB;
var EMissileInteraction		MissileIntA, MissileIntB;
var int						iChosenWireA, iChosenWireB;
var bool					bPendingCut;
var float					fCutTimer;

var bool					bDefused;
var eMissileState			eState;
var float					CapOpenedOffset,
							TubeExtractedOffset,
							CurrentOffset;

var	Sound					OpeningSound;
var Sound					CutWireSound;
var Sound					BumpSound;

native(2010) final function SwitchState( eMissileState newState );

function Trigger( actor other, Pawn eventInstigator, optional name eventID )
{
	switch( eState )
	{
	case CMIS_Closed:
	case CMIS_Closing:	
		SwitchState(CMIS_Opening); 
		break;
	case CMIS_Opening:
	case CMIS_Opened:	
		SwitchState(CMIS_Closing); 
		break;
	}
}

function ReceiveMessage( EGameplayObject Sender, EGOMsgEvent Event )
{
	if( Event == GOEV_TakeDamage && Sender == Head )
		DestroyObject();
}

event SetDefaults()
{
	if(StaticMesh == None || StaticMesh.Name == 'g_o')
	{
		SetStaticMesh(StaticMesh(DynamicLoadObject("IngredientsCoop_Obj.missile.Cruise_MissileBody", class'StaticMesh')));
		HeadInfo.PartMesh = StaticMesh(DynamicLoadObject("IngredientsCoop_Obj.missile.Cruise_MissileInterior", class'StaticMesh'));
		TubeInfo.PartMesh = StaticMesh(DynamicLoadObject("IngredientsCoop_Obj.missile.Cruise_Missile_Tube", class'StaticMesh'));
	}
}

cpptext
{
	virtual void PostBeginPlay();
	virtual void PostScriptDestroyed();
	virtual UBOOL Tick( FLOAT DeltaTime, enum ELevelTick TickType );
	virtual void RefreshAllParts();
	void UpdatePart( AEGameplayObject** part, UClass *objClass, const FsPartInfo &info, AEGameplayObject* objBase );
	void SetInteraction( AEMissileInteraction **missileInt, UBOOL bInverted );
	void SwitchState( eMissileState newState );
	INT GetChosenWire( AECruiseMissileHead *missileHead );
	void CutSuccess( AActor *missileHead );
	void Defuse( AECruiseMissileHead *head );
	void Detonate();
	virtual UBOOL CollectStaticMeshes(TArray<UStaticMesh*> &, const FZoneBits *_zonebits);
	virtual void NotifyBump(AActor *Other, int Pill);
}

defaultproperties
{
    HeadInfo=(PartMesh=None,PartCollMesh=None,PartTranslation=(X=85.973999,Y=0.050000,Z=-0.078000),PartRotation=(Pitch=0,Yaw=0,Roll=0))
    TubeInfo=(PartMesh=None,PartCollMesh=None,PartTranslation=(X=0.000000,Y=0.000000,Z=-1.511000),PartRotation=(Pitch=0,Yaw=0,Roll=0))
    fCutTimer=2.000000
    CapOpenedOffset=30.000000
    TubeExtractedOffset=6.000000
    OpeningSound=Sound'Coop_ChemB_Sfx.Play_Sfx_MissOpen'
    CutWireSound=Sound'Coop_GCS_SFX.Play_Bomb_CutW'
    BumpSound=Sound'Coop_ChemB_Sfx.Play_Sfx_MissLand'
    bDestroyOnlyByExplosion=True
    Begin Object Class=ExplosionComponent Name=ExplosionComponent14
        Damage=5000.000000
        MinRadius=500.000000
    End Object
    ExplosionComponent=ExplosionComponent'EchelonIngredient.ExplosionComponent14'
    HeatIntensity=0.200000
}
