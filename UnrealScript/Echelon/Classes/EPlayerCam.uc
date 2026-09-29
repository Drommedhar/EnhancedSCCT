//=============================================================================
// EPlayerCam
//
// PlayerCam
//=============================================================================
class EPlayerCam extends Actor
	config(SplinterCell3Settings)
	native;

var()		ECamParam			m_camParam[NUMCAMMODE];	// taken from Actor.uc
var()		ECamMode			m_camMode;
var			EVolumeSize			m_volSize;
var			EPlayerController	m_EPC;
var			EPawn				m_sam;
var			float				m_prevTargetZ;
var			vector				m_prevLocalTarget;
var			float				m_prevDistance;
var			float				m_prevIdealDistance;
var			bool				m_rotatedSam;
var			bool				m_freeCam;
var			bool				m_fixeCam;
var			bool				m_fixedTarget;
var			bool				m_fixedLocation;
var			bool				m_forceRotation;
var			bool				m_skipInterpole;
var			float				m_fixedTargetSpeed;
var			float				m_fixedLocationSpeed;
var			float				m_extraOffsetZ;
var			float				m_extraOffsetX;
var			float				m_CTERatio;
var			vector				m_forceTargetOffset;
var			vector				m_fixedTargetPos;
var			vector				m_fixedTargetPos2;
var			vector				m_fixedLocationPos;
var			vector				m_fixedLocationPos2;
var			vector				m_prevStartPos;
var			vector				m_prevOffset;
var			vector				m_prevGlobalOffset;
var			rotator				m_targetRotation;
var			float				m_forcedPawnHeight;
var			float				m_prevCloseupAdjust;
var			float				m_dampedTurn;
var			float				m_dampedLookUp;
var			int					m_hitRoll;
var			int					m_hitFadeOut;
var			int					m_tiltPitch;
var			int					m_tiltTargetPitch;
var			int					m_tiltSpeed;
var			int					m_tiltFadeOut;
var			int					m_shakeRoll;
var			int					m_shakeTargetRoll;
var			int					m_shakeSpeed;
var			int					m_shakeFadeOut;
var			int					m_flipCrouch;
var			int					m_abMaxPitch;

// Rotation
var() config	float	m_yawSpeed;
var() config	float	m_pitchSpeed;
var() config	int		m_minPitch;
var() config	int		m_maxPitch;
var() config	float	m_pitchCurveBias;
var() config	float	m_constraintSpeed;

// Distance
var() config	float	m_absoluteMinDist;
var() config	float	m_targetZMaxDist;
var() config	float	m_collisionRadius;
var() config	float	m_collisionHeight;
var() config	float	m_NPCDistance;
var() config	float	m_minCleanDist;
var() config	float	m_closeupDist;
var() config	float	m_closeupHeight;
var() config	float	m_closeupDamping;

// Offset
var(EPlayerCamOffset) float		m_offsetX;
var(EPlayerCamOffset) float		m_speed;
var(EPlayerCamOffset) float		m_limitY;
var(EPlayerCamOffset) float		m_maxZ;
var(EPlayerCamOffset) float		m_minStandZ;
var(EPlayerCamOffset) float		m_minCrouchZ;
var(EPlayerCamOffset) INT		m_offsetYaw;
var(EPlayerCamOffset) INT		m_offsetPitch;
var					  vector	m_offsetPos;
var					  rotator	m_offsetRot;

// Camera extra features
var bool	m_original;
var float	m_oldModeDist;
var float	m_strafeOffset;
var	float	m_prevStrafeOffset;
var float	m_endStrafeOffset;
var float	m_blendStrafeOffset;
var float	m_oldTargetPosZ;

// Camera raycast optimisations
var float	m_rcLastStrafeLeftRatio;
var float	m_rcLastStrafeRightRatio;
var float	m_rcLastLeftColl;
var float	m_rcLastRightColl;
var float	m_rcLastUpColl;

native(1117) final function InitCameraSettings();
native(1118) final function FollowingRotation(actor ViewActor);
native(1119) final function FollowingCalcView(actor ViewActor, out vector CameraLocation, out rotator CameraRotation);
native(1120) final function SetMode(ECamMode mode);
native(1140) final function UpdateView(Rotator rot, bool relative);
native(1141) final function UpdateOffset();
native(2237) final function Shake(int strenght, int speed, int fadeOut, optional bool noRumble);

// state override
function UpdateRotation(actor ViewActor);
function bool CalcView(actor ViewActor, out vector CameraLocation, out rotator CameraRotation);

function Hit(int strenght, int fadeOut, optional bool noRumble)
{
	if(!noRumble)
	{
        EPlayerController(Owner).RumbleShake(0.1, 1.0, 0.0); //will shake all player controller rumbler
	}
	m_hitRoll = strenght;
	m_hitFadeOut = fadeOut;
}

function Tilt(int strenght, int speed, int fadeOut, optional bool noRumble)
{
	if(!noRumble)
	{
		EPlayerController(Owner).RumbleShake(0.3, 0.75, 0.0); //will shake all player controller rumbler
	}
	m_tiltPitch = strenght;
	m_tiltTargetPitch = strenght;
	m_tiltSpeed = speed;
	m_tiltFadeOut = fadeOut;
}

function ResetEffects()
{
	m_hitRoll = 0;
	m_tiltPitch = 0;
	m_tiltTargetPitch = 0;
	m_shakeRoll = 0;
	m_shakeTargetRoll = 0;
}

function PostBeginPlay()
{
	// Read Settings from SplinterCell3Settings.ini
	InitCameraSettings();

	// Some default values
	m_prevDistance = 200.0;
	m_prevIdealDistance = 200.0;
}

function SetFixeTarget(vector targetPos, float speed, optional vector targetPos2, optional float forcedPawnHeight)
{
	m_forcedPawnHeight = forcedPawnHeight;
	m_fixedTargetSpeed = speed;
	m_fixedTargetPos = targetPos;
	m_fixedTargetPos2 = targetPos2;
	m_fixedTarget = true;
}

function StopFixeTarget()
{
	m_fixedTarget = false;
	m_forcedPawnHeight = 0;
}

function SetFixeRotation(rotator targetRot)
{
	m_forceRotation = true;
	m_targetRotation = targetRot;
}

function StopFixeRotation()
{
	m_forceRotation = false;
}

function SetFixeLocation(vector locationPos, float speed, optional vector locationPos2)
{
	m_fixedLocationSpeed = speed;
	m_fixedLocationPos = locationPos;
	m_fixedLocationPos2 = locationPos2;
	m_fixedLocation = true;
}

function StopFixeLocation()
{
	m_fixedLocation = false;
}

function float GetCurrentDistance()
{
	return m_camParam[m_camMode].Distance[m_volSize];
}

auto state s_Following
{
	function BeginState()
	{
		local vector p;
		local rotator r;
		// Always update cam pos/rot when switching mode - for streaming
		if( m_EPC != None )
		{
			CalcView(m_EPC.ViewTarget, p, r);
			UpdateRotation(m_EPC.ViewTarget);
		}
	}

	function UpdateRotation(actor ViewActor)
	{
		FollowingRotation(ViewActor);
	}

	function bool CalcView(actor ViewActor, out vector CameraLocation, out rotator CameraRotation)
	{
		FollowingCalcView(ViewActor, CameraLocation, CameraRotation);
		return true;
	}
}

state s_Fixed
{
	function BeginState()
	{
		ResetEffects();
		UpdateView(m_EPC.Rotation, false);
	}

	function EndState()
	{
		ResetEffects();
	}

	function UpdateRotation(actor ViewActor)
	{
		UpdateView(m_EPC.Rotation, false);
	}
}

state s_Offset extends s_Fixed
{
	function BeginState()
	{
		Super.BeginState();
		m_offsetPos.X = m_offsetX;
		m_offsetPos.Y = 0;
		m_offsetRot = Rot(0,0,0);
	}

	function UpdateRotation(actor ViewActor)
	{
		UpdateOffset();
	}
}

cpptext
{
	UBOOL LoadCamMode(ECamMode mode);
	FString GetCamModeStringFromEnum(ECamMode mode);
	ECamMode GetCamModeEnumFromString(FString &text);

	EVolumeSize FindVolumeSize(AActor *Actor);
	void UpdateRotationForSam();
	void UpdateLocationForSamOrg();
	void UpdateLocationForSam();
	void UpdateRotationForOther(AActor *Actor);
	void UpdateLocationForOther(AActor *Actor);
	UBOOL ResetRotation();
	void UpdateView(FRotator rot, UBOOL relative);
	void ResetEffects();

	FVector CheckCollision(FVector &startPos, FVector &endPos, FVector &extent, DWORD TRACE_Flags, UBOOL BSPOnly, UBOOL& HitBsp);
	FLOAT LinearBias(FLOAT strenght, FLOAT cut, FLOAT slope);
	void SetMode(ECamMode newMode);
	void Shake(int strenght, int speed, int fadeOut, UBOOL noRumble=false);

#ifndef RETAIL
	void RenderDebug(FLevelSceneNode* SceneNode, FRenderInterface* RI);
#endif
}

defaultproperties
{
    m_offsetX=50.0000000
    m_speed=150.0000000
    m_limitY=55.0000000
    m_maxZ=125.0000000
    m_minStandZ=15.0000000
    m_minCrouchZ=-50.0000000
    m_offsetYaw=4500
    m_offsetPitch=4500
    bHidden=true
}