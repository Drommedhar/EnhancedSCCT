class SCX_basic_material extends RenderedMaterial
	editinlinenew
	native;

struct native SCX_basic_material_state
{
	var int Pad; // Important, it will make the start of structure aligned by 4 bytes.
	var() byte SpecularExponentMapFactor;
	var() byte SpecularExponentLevel;
	var() byte SpecularMaskMapFactor;
	var() byte SpecularMaskLevel;
	var() byte SpecularFresnelTerm;
	var() byte LightingTranslucency;
	var() byte SpecularBrightness, SpecularHue, SpecularSaturation;
	var() byte DiffuseBrightness, DiffuseHue, DiffuseSaturation;
	var() byte EnvironmentBrightness, EnvironmentHue, EnvironmentSaturation;
	var() byte PunchThroughLevel;
	var() byte WaterLevel;
};

enum SpecSrc
{
	SpecSrc_SRed,
	SpecSrc_SGreen,
	SpecSrc_SBlue,
	SpecSrc_NAlpha
};

var() editinlineuse Texture Base;
var(TextureTransform) editinline TexTransform BaseTransform;
var() editinlineuse Texture Normal;
var(TextureTransform) editinline TexTransform NormalTransform;
var() editinlineuse Texture SpecularMask;
var(TextureTransform) editinline TexTransform SpecularTransform;
var() editinlineuse Cubemap Environment;
var() editinlineuse Texture HeightMap;
var() editinlineuse Texture HDRMask;
var int pad;
var() SpecSrc SpecularSource;
var() byte SpecularExponentMapFactor;
var() byte SpecularExponentLevel;
var() byte SpecularMaskMapFactor;
var() byte SpecularMaskLevel;
var() byte SpecularFresnelTerm;
var() byte HDRMaskMapFactor;
var() byte HDRMaskLevel;
var() byte LightingTranslucency;
var() byte SpecularBrightness, SpecularHue, SpecularSaturation;
var() byte DiffuseBrightness, DiffuseHue, DiffuseSaturation;
var() byte EnvironmentBrightness, EnvironmentHue, EnvironmentSaturation;
var() byte WrapBrightness, WrapHue, WrapSaturation;
var() byte WrapLevel;
var() byte PunchThroughLevel;
var() byte WaterLevel;
var() byte HeightScale;

// interior material
var(Interior) editinlineuse Texture Interior;
var(Interior) editinline TexTransform InteriorTransform;
var(Interior) editinlineuse Texture InteriorNormal;
var(Interior) editinline TexTransform InteriorNormalTransform;

// material state
var(State) editinlineuse Texture RainNormal;
var(State) float RainScale;
var(State) SCX_basic_material_state StateWet, StateRain;

defaultproperties
{
    SpecularExponentLevel=255
    SpecularMaskMapFactor=128
    SpecularFresnelTerm=255
    HDRMaskLevel=128
    SpecularBrightness=255
    SpecularSaturation=255
    DiffuseBrightness=255
    DiffuseSaturation=255
    EnvironmentBrightness=255
    EnvironmentSaturation=255
    WrapBrightness=255
    WrapSaturation=255
    HeightScale=32
    RainScale=1.000000
    StateWet=(SpecularExponentLevel=255,SpecularMaskMapFactor=128,SpecularFresnelTerm=255,SpecularBrightness=255,SpecularSaturation=255,DiffuseBrightness=255,DiffuseSaturation=255,EnvironmentBrightness=255,EnvironmentSaturation=255)
    StateRain=(SpecularExponentLevel=255,SpecularMaskMapFactor=128,SpecularFresnelTerm=255,SpecularBrightness=255,SpecularSaturation=255,DiffuseBrightness=255,DiffuseSaturation=255,EnvironmentBrightness=255,EnvironmentSaturation=255)
}
