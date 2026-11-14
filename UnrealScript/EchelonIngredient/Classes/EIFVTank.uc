class EIFVTank extends EBaseTurret
	native;

#exec OBJ LOAD FILE=..\Sounds\SCX_DestroyableObject.uax

var()	sPartInfo		HatchInfo, CannonInfo;
var()	EVolumeTrigger	GrenadeDetector;
var		EGameplayObject	goHatch, goCannon;

var		float			PatrolTurretRotTime;
var		float			PatrolGunRotTime;
var		bool			PatrolTurretMode;	//true is rotating, false is stopped
var		bool			PatrolGunMode;		//true is rotating, false is stopped
var		float			fGunIsReadyToFire;	//rotating gun needs a warmup rotation, when this is <= 2, gun is not ready to fire
var		float			PatrolTurretRotSide;
var		float			PatrolGunRotSide;

var()	int				GunMaxPitch;
var()	int				GunMinPitch;
var		int				GunAimPitch;
var		int				LastKnownTargetYaw; //target has been seen (-1) not seen
var		float			LastKnownTargetTime;//randomize yaw around there for a while

var		float			TimerBoost;
var		Sound			RandomBoost;

function Timer()
{
	DestroyObject();
	PlaySound(Sound'SCX_DestroyableObject.Play_Sfx_Cargo_Explosion_1', SLOT_SFXNoOcc);
}

function Trigger(Actor Other, Pawn EventInstigator, optional Name EventID)
{
	if (Other == GrenadeDetector)
	{
		GrenadeDetector.SetCollision(false);
		GrenadeDetector = None;
		SetTimer(2.0f, false);
	}
	else
		Super.Trigger(Other, EventInstigator, EventID);
}

event SetDefaults()
{
	if (StaticMesh == None || StaticMesh.Name == 'g_o')
	{
		SetStaticMesh(StaticMesh(DynamicLoadObject("08_SeoulOne_OBJ.Vehicules.Tank86IFV_SE1", class'StaticMesh')));
		SetCollisionPrim(StaticMesh(DynamicLoadObject("08_SeoulOne_OBJ.Vehicules.Tank86IFV_SE1_COL", class'StaticMesh')));
	}

	if (HatchInfo.PartMesh == None)
	{
		HatchInfo.PartMesh = StaticMesh(DynamicLoadObject("08_SeoulOne_OBJ.Vehicules.Tank86IFVTurret_SE1", class'StaticMesh'));
		HatchInfo.PartCollMesh = StaticMesh(DynamicLoadObject("08_SeoulOne_OBJ.Vehicules.Tank86IFVTurret_SE1_COL", class'StaticMesh'));
		HatchInfo.PartTranslation = vect(32, 0, 192);
	}

	if (CannonInfo.PartMesh == None)
	{
		CannonInfo.PartMesh = StaticMesh(DynamicLoadObject("08_SeoulOne_OBJ.Vehicules.Tank86IFVGat_SE1", class'StaticMesh'));
		CannonInfo.PartCollMesh = StaticMesh(DynamicLoadObject("08_SeoulOne_OBJ.Vehicules.Tank86IFVGat_SE1_COL", class'StaticMesh'));
		CannonInfo.PartTranslation = vect(113, -3, 2);
	}

	if (MuzzleMesh == None)
		MuzzleMesh = StaticMesh(DynamicLoadObject("Ingredients_obj.Sfx.MuzzleFlash_Shotgun_SFX", class'StaticMesh'));
}

cpptext
{
	virtual void PostBeginPlay();
	virtual void PostScriptDestroyed();
	virtual void SelectLinked(TArray<AActor*> &LinkedActors);
	virtual void RefreshAllParts();
	virtual void CheckForErrors();

	virtual UBOOL SeePoint( FVector& Point, AActor* TargetActor );
	virtual AActor* GetFireStart( FVector &fireStart );
	virtual FVector GetSensorPosition();
	virtual FVector GetSensorDirection();
	virtual void SetSensorRotation( const FRotator &NewRotation );
	virtual void EnteredState( const eSensorState &newState );
	virtual void RotateIntoValidRange( FLOAT DeltaTime );
	virtual UBOOL IsWithinRotationRange( const FRotator &WantedRotation );
	virtual void AdjustTrajectory( FLOAT DeltaTime, FRotator WantedRotation, UBOOL PlayScan );
	void DecideKnowLocation(FLOAT DeltaTime);
	void DecideYawRotation(FLOAT DeltaTime, FRotator &in_rot);
	void DecidePitchRotation(FLOAT DeltaTime, FRotator &in_rot);
	void ValidateAiming(FLOAT DeltaTime, FRotator &in_rotsrc, FRotator &in_rotdst);
	virtual void ClampWantedRotPitch(INT &in_rot);
	virtual void CheckLineTrace( const FLOAT &deltaTime );
    virtual UBOOL CollectStaticMeshes(TArray<UStaticMesh*> &sm, const FZoneBits *_zonebits);
	virtual UBOOL ProcessDetectMovement( AActor *newTarget, FLOAT &out_fDetectionValue );
	virtual UBOOL ProcessDetectHeat( AActor *newTarget , FLOAT &out_fDetectionValue );

#ifndef RETAIL
	virtual void RenderDebug(FLevelSceneNode* SceneNode, FRenderInterface* RI);
#endif

	virtual void FireEffect( const FVector &bulletDir );
	void UpdatePart( AEGameplayObject** part, const FsPartInfo &info, AEGameplayObject* partBase );
	UBOOL Tick( FLOAT DeltaTime, enum ELevelTick TickType );
}

defaultproperties
{
    HatchInfo=(PartMesh=None,PartCollMesh=None,PartTranslation=(X=0.000000,Y=0.000000,Z=0.000000),PartRotation=(Pitch=0,Yaw=0,Roll=0))
    CannonInfo=(PartMesh=None,PartCollMesh=None,PartTranslation=(X=0.000000,Y=0.000000,Z=0.000000),PartRotation=(Pitch=0,Yaw=0,Roll=0))
    PatrolTurretRotSide=1.000000
    PatrolGunRotSide=1.000000
    GunMaxPitch=2700
    GunMinPitch=-1500
    LastKnownTargetYaw=-1
    RandomBoost=Sound'SCX_Tank.Play_random_Sfx_Tank_Boost'
    BulletsPerMinute=300.000000
    MuzzleOffset=(X=175.000000,Y=0.000000,Z=0.000000)
    SoundBurstStart=Sound'SCX_Tank.Play_Sfx_Tank_Bur_1'
    SoundBurstEnd=Sound'SCX_Tank.StopNgo_Tank_BurEnd'
    PatrolAngle=360
    PatrolSpeed=6
    RotationVelocity=8000
    SensorThreshold=0.500000
    Sound_Rot_Loop=Sound'SCX_Tank.Play_Sfx_Tank_Turret_Mov_1'
    Sound_Rot_End=Sound'SCX_Tank.Stop_Tank_Turret'
    SoundZoom=Sound'SCX_Tank.Play_Sfx_TankTurret_Detect_1'
    m_bPlayIfSameZone=True
    DrawType=DT_StaticMesh
    AmbientPlaySound=Sound'SCX_Tank.Play_Sfx_Tank_Idle_1'
    AmbientStopSound=Sound'SCX_Tank.Stop_Sfx_Tank_Idle_1'
    CollisionRadius=1.000000
    CollisionHeight=1.000000
    ColFlagPlayer=ECF_BlockCP
    ColFlagNPC=ECF_BlockCP
    ColFlagProj=ECF_Block
    ColFlagCamera=ECF_BlockCP
    ColFlagNPCShot=ECF_Block
    ColFlagNPCVision=ECF_Block
}
