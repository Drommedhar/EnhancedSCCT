class SCX_eev_material extends RenderedMaterial
	editinlinenew
	native;

var() byte GlowBrightness;
var() byte GlowHue;
var() byte GlowSaturation;
var() byte GlowAmbient;
var() byte VolumeBrightness;
var() vector VolumeVelocityA;
var() vector VolumeVelocityB;
var() float  VolumeScaleA;
var() float  VolumeScaleB;
var() byte SideFade;

var transient Material OriginalMaterial;
var float Alpha;
var Plane GlowColor;

defaultproperties
{
    GlowBrightness=32
    GlowHue=200
    GlowSaturation=150
    GlowAmbient=32
    VolumeBrightness=255
    VolumeVelocityA=(X=0.5000000,Y=0.0000000,Z=0.0000000)
    VolumeVelocityB=(X=0.0000000,Y=0.3153000,Z=0.2543000)
    VolumeScaleA=1.0000000
    VolumeScaleB=1.0000000
    Alpha=1.0000000
}