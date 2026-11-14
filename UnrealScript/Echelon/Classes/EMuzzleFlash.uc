class EMuzzleFlash extends Actor
	native;

var float	DefaultLength, DefaultDrawScale;
var float	DistanceScale;
var vector	DefaultDrawScale3D;
var ELight	Light;
var bool	bUseLight;

// bad fps hack
var float	FlashTime;
var bool	bFlashed;
var int		RotationAngle;

const UNDEFINED_DIST_SCALE = -1;

event SetupRelative(actor newBase, vector offset, StaticMesh mesh)
{
	SetBase(newBase);
	SetRelativeLocation(offset);
	SetStaticMesh(mesh);

	DefaultDrawScale = DrawScale;
}

event Flash(optional float Duration)
{
	local float r, scale;
	local vector scale3D;
	local int m;

	if (StaticMesh == None)
		return;

	bIgnoreStasis = true;
	bStasis = false;

	// Create light at first flash
	if (bUseLight && Light == None)
	{
		Light = spawn(class'EDynamicLight', self);
		Light.SetBase(Base);
		Light.DiffuseRadius = 250;
		Light.SpecularRadius = 250;
		Light.bEnableSpecular = false;
		Light.bForceLightInclusion = true;
		Light.LightBrightness = 192;
		Light.LightHue = 30;
		Light.LightSaturation = 170;
	}

	// Unhide
	bHidden = false;
	if (bUseLight)
		Light.LightType = LT_Steady;

	// Rotate it randomly (in 90 degree angle)
	r = FRand();
	m = int(4 * r);
	SetRelativeRotation(RotationAngle * m * Rot(0, 0, 1));

	// Scale it
	scale = (0.25f * DefaultDrawScale);
	SetDrawScale(DefaultDrawScale - scale + (FRand() * 4.0f * scale));

	// Flash are scaled if too close to the hit position
	if (DistanceScale != UNDEFINED_DIST_SCALE)
	{
		scale3D.X = DistanceScale;
		scale3D.Y = DefaultDrawScale3D.Y;
		scale3D.Z = DefaultDrawScale3D.Z;
		SetDrawScale3D(scale3D);
		DistanceScale = UNDEFINED_DIST_SCALE;
	}
	else
		SetDrawScale3D(DefaultDrawScale3D);

	FlashTime = Duration;
	bFlashed = true;
}
function Timer()
{
	bIgnoreStasis = false;
	bStasis = true;

	bHidden = true;
	if (bUseLight)
		Light.LightType = LT_None;
}

// hack for bad fps proto
function Tick(float deltaTime)
{
	Super.Tick(deltaTime);

	if (!bFlashed)
		return;

	if (FlashTime > 0.05)
	{
		Timer();
		bFlashed = false;
	}
	FlashTime += deltaTime;
}

defaultproperties
{
    DefaultDrawScale=1.000000
    DistanceScale=-1.000000
    DefaultDrawScale3D=(X=1.000000,Y=1.000000,Z=1.000000)
    bUseLight=True
    RotationAngle=16383
    bHidden=True
    DrawType=DT_StaticMesh
    StaticMesh=StaticMesh'Ingredients_obj.Sfx.MuzzleFlash_Rifle_SFX'
    HeatIntensity=1.000000
}
