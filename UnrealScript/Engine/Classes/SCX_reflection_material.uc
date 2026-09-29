class SCX_reflection_material extends RenderedMaterial
	editinlinenew
	native;

var() editinlineuse Texture Base;
var() editinlineuse Texture Dirt;
var() editinlineuse Texture CleanMask;
var(TextureTransform) editinline TexTransform CleanMaskTransform;
var() byte Reflectivity;
var() byte DiffuseBrightness, DiffuseHue, DiffuseSaturation;

var plane	ReflectionPlane;
var int		ZoneIdx;

defaultproperties
{
    Reflectivity=128
    DiffuseBrightness=255
    DiffuseSaturation=255
}