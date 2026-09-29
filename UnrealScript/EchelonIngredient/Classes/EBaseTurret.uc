class EBaseTurret extends ESensor
	abstract
	native;

var(ETurret)		bool	ShootUponDetection;		// FollowUponDetection must be true. True will damage actor in line of sight
var(ETurret)		float	ShootDetectionDelay;	// Number of seconds elapsing from the time the Target is detected to its shooting
var(ETurret)		float	BulletsPerMinute;		// Number of bullet per minutes
var(ETurret)		int		BulletDamage;			// Damage each bullet does 

var(ETurret)		Actor	FixedTarget;
var(ETurret)		int		iFireModifierAngle;
var(ETurret)		int		iTracerPerNbBullets;	// 1 tracer every x bullets
var					float	fBulletElapsedTime;		// Time elapsed since last bullet was shot
var					int		iFiredBullets;
var(ETurret)(Burst)	float	fBurstOdds;				// 0 means no burst
var(ETurret)(Burst)	float	fBurstDelayRange;
var					float	fBurstDelay;			// Burst between some bullets

var EMuzzleFlash	MuzzleFlash;
var	Vector			MuzzleOffset;
var StaticMesh		MuzzleMesh;
var Sound			SoundBurstStart;
var Sound			SoundBurstEnd;

// Aim at chest
function float GetHeightFactor()
{
	return 0.4;
}

state() s_Deactivated
{
	function BeginState()
	{
		Super.BeginState();

		Level.AddChange(self, AI_CHANGED_TURRET);
	}
	function EndState()
	{
		Super.EndState();
		// Remove it when not deactivated anymore ...
		RemoveChangedActor();
	}
}

cpptext
{
	virtual void PostBeginPlay();
	virtual void PostScriptDestroyed();
	virtual UBOOL Tick( FLOAT DeltaTime, enum ELevelTick TickType );
	virtual AActor* GetFireStart( FVector &fireStart );
	virtual void SpawnWallHit( const AActor *hitActor, const FVector &hitLocation, const FVector &hitNormal, const FVector &hitDir, UMaterial *material, UBOOL bSilent = false );
	virtual void CheckLineTrace( const FLOAT &deltaTime );
	virtual void FireEffect( const FVector &bulletDir );
	virtual UBOOL ProcessDetectedPawn();
	virtual AActor* GetDefaultTarget();
}

defaultproperties
{
    ShootUponDetection=True
    BulletsPerMinute=500.000000
    BulletDamage=100
    iFireModifierAngle=5
    fBurstOdds=0.450000
    fBurstDelayRange=1.000000
    MuzzleOffset=(X=0.000000,Y=0.000000,Z=0.000000)
    PatrolSpeed=8
    RotationVelocity=6000
    SensorType=DETECT_Heat
    SensorThreshold=0.010000
    SensorDetectionType=SCAN_ChangedActorsAndPlayers
    FollowUponDetection=True
    ColFlagProj=ECF_None
}
