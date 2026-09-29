class EBaseCam extends ESensor
	abstract
	native;

#exec OBJ LOAD FILE=..\Sounds\SCX_Camera.uax
#exec OBJ LOAD FILE=..\Sounds\SCX_Barks_CameraSpanish.uax
#exec OBJ LOAD FILE=..\Sounds\SCX_Barks_CameraKorean.uax
#exec OBJ LOAD FILE=..\Sounds\SCX_Barks_CameraJapan.uax
#exec OBJ LOAD FILE=..\Sounds\SCX_Barks_CameraUsa.uax

var(ESensor)(Camera)float			IRConeScale;
var					EGameplayObject IRCone;
var					StaticMesh		IRConeMesh;

//Sounds
var(Sound) SoundData Sound			LocationSound;
var Sound							SamDetected;
var Sound							BodyDetected;
var Sound							PlayedSound;
var float							SoundTimer;

function PostBeginPlay()
{
	Super.PostBeginPlay();

	if ( EchelonLevelInfo(Level).Country == MC_LatinAmerica )
	{
		SamDetected = Sound'SCX_Barks_CameraSpanish.Play_random_EXS_Cam_See_Int';
		BodyDetected = Sound'SCX_Barks_CameraSpanish.Play_random_EXS_Cam_See_Bod';
	}
	else if ( EchelonLevelInfo(Level).Country == MC_Korea )
	{
		SamDetected = Sound'SCX_Barks_CameraKorean.Play_random_EXK_Cam_See_Int';
		BodyDetected = Sound'SCX_Barks_CameraKorean.Play_random_EXK_Cam_See_Bod';
	}
	else if ( EchelonLevelInfo(Level).Country == MC_USA )
	{
		SamDetected = Sound'SCX_Barks_CameraUsa.Play_random_EXU_Cam_See_Int';
		BodyDetected = Sound'SCX_Barks_CameraUsa.Play_random_EXU_Cam_See_Bod';
	}
	else //Japan
	{
		SamDetected = Sound'SCX_Barks_CameraJapan.Play_random_EXJ_Cam_See_Int';
		BodyDetected = Sound'SCX_Barks_CameraJapan.Play_random_EXJ_Cam_See_Bod';
	}

	SurfaceType = SURFACE_MetalHard;
	SoundTimer = 0.0f;
}

function Jammed()
{   //Lil Hitpoint hack to stop the ambient sound of the cam when jammed. 
	//Actors with 0 Hitpoints don't get checked for ambient sound triggering.
	StopAllSoundsActor(false);
	bInAmbientRange = false;
	HitPoints = 0;
	GotoState('s_jammed');
}

function UnJammed()
{
	HitPoints = 100;
	GotoState('s_Patrol');
}

state s_Jammed
{
	function BeginState()
	{
		// change camera look to reflect jamming
		Style = STY_Translucent;

		SetTimer(1,true);
	}

	function EndState()
	{
		Style = default.Style;
	}

	function Timer()
	{
		Spawn(class'XImpactGeneric', self,,location+(FRand()*Vect(10,8,5)));
	}
}

state s_Alert
{
	function BeginState()
	{
		Super.BeginState();
		PlayedSound = None;
	}

	function Tick( float DeltaSec )
	{
		Super.Tick( DeltaSec );
		
		if( fDetectionElapsedTime >= ( AlarmDetectionDelay * 0.9f ) )
		{
			if ( Level.TimeSeconds - SoundTimer >= 15.0f && PlayedSound == None )
			{
				if ( Target.bIsPlayerPawn )
				{
					//Sam was detected
					PlaySound( SamDetected, SLOT_SFX );
					PlayedSound = SamDetected;
				}
				else if ( Target.bIsPawn )
				{
					//A body was found
					PlaySound( BodyDetected, SLOT_SFX );
					PlayedSound = BodyDetected;
				}
			}
		}

		if ( PlayedSound != None && !IsPlaying(PlayedSound) )
		{
			PlaySound( LocationSound, SLOT_SFX );
			SoundTimer = Level.TimeSeconds;
			PlayedSound = None;
		}
	}
}

state s_Destructed
{
	function BeginState()
	{
		Super.BeginState();

		//log("EBaseCam s_Destructed state BeginState() function");

		Level.AddChange(self, AI_CHANGED_BROKEN_CAMERA);
	}
}

event SetDefaults()
{
	Super.SetDefaults();
	if(IRConeMesh == None)
		IRConeMesh = StaticMesh(DynamicLoadObject("Ingredients_obj.ConeFadeOut.SCX_ConeFadeOut", class'StaticMesh'));
}

cpptext
{
	virtual void PostBeginPlay();
	virtual void PostScriptDestroyed();
	virtual void EnteredState( const eSensorState &newState );
	virtual void SetSensorRotation( const FRotator &NewRotation );
    virtual UBOOL CollectStaticMeshes(TArray<UStaticMesh*> &, const FZoneBits *_zonebits);
	virtual void SetMalfunctionning( UBOOL bOn );
}

defaultproperties
{
    IRConeScale=1.000000
    PatrolSpeed=10
    RotationVelocity=3000
    AlarmDetectionDelay=1.000000
    FollowUponDetection=True
    HeadBone="Cam"
    BodyBone="dock"
    Sound_Rot_Loop=Sound'SCX_Camera.Play_Sfx_CameraLoop'
    Sound_Rot_End=Sound'SCX_Camera.Stop_Sfx_CameraLoop'
    SoundZoom=Sound'SCX_Camera.Play_Sfx_CameraZoom'
    SoundReverse=Sound'SCX_Camera.Play_Sfx_CameraTurn'
    ChangeListWhenDamaged=False
    bDynSkinOverwrite=True
    SurfaceType=SURFACE_MetalHard
    ColFlagProj=ECF_None
    HeatIntensity=0.800000
}
