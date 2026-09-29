class SCX_glass_material extends RenderedMaterial
	editinlinenew
	native;

struct native SCX_glass_material_state
{
	var   int  pad;
    var() byte Alpha;
	var() byte SpecularExponentMapFactor;
	var() byte SpecularExponentLevel;
	var() byte SpecularMaskMapFactor;
	var() byte SpecularMaskLevel;
	var() byte SpecularFresnelTerm;
	var() byte LightingTranslucency;
	var() byte DiffuseBrightness, DiffuseHue, DiffuseSaturation;
	var() byte EnvironmentBrightness, EnvironmentHue, EnvironmentSaturation;
	var() byte WaterLevel;
};

var() editinlineuse Texture Base;
var(TextureTransform) editinline TexTransform BaseTransform;
var() editinlineuse Texture Normal;
var(TextureTransform) editinline TexTransform NormalTransform;
var() editinlineuse Cubemap Environment;
var() editinlineuse Texture HeightMap;
var() byte Alpha;
var() bool bEnableZWrite;
var() bool bCastShadow;
var() byte SpecularExponentMapFactor;
var() byte SpecularExponentLevel;
var() byte SpecularMaskMapFactor;
var() byte SpecularMaskLevel;
var() byte SpecularFresnelTerm;
var() byte LightingTranslucency;
var() byte DiffuseBrightness, DiffuseHue, DiffuseSaturation;
var() byte EnvironmentBrightness, EnvironmentHue, EnvironmentSaturation;
var() byte WaterLevel;
var() byte HeightScale;

// material state
var(State) editinlineuse Texture RainNormal;
var(State) float RainScale;
var(State) SCX_glass_material_state StateWet, StateRain;

defaultproperties
{
    Alpha=255
    SpecularExponentLevel=255
    SpecularMaskMapFactor=128
    SpecularFresnelTerm=255
    LightingTranslucency=255
    DiffuseBrightness=255
    DiffuseSaturation=255
    EnvironmentBrightness=255
    EnvironmentSaturation=255
    HeightScale=32
    RainScale=1.000000
    StateWet=(Alpha=255,SpecularExponentLevel=255,SpecularMaskMapFactor=128,SpecularFresnelTerm=255,LightingTranslucency=255,DiffuseBrightness=255,DiffuseSaturation=255,EnvironmentBrightness=255,EnvironmentSaturation=255)
    StateRain=(Alpha=255,SpecularExponentLevel=255,SpecularMaskMapFactor=128,SpecularFresnelTerm=255,LightingTranslucency=255,DiffuseBrightness=255,DiffuseSaturation=255,EnvironmentBrightness=255,EnvironmentSaturation=255)
}
