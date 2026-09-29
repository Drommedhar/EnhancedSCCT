class SCX_rain_material extends RenderedMaterial
	editinlinenew
	native;

var() editinlineuse Texture Base;
var(TextureTransform) editinline TexTransform BaseTransform;
var() byte Alpha;
var() byte DiffuseBrightness, DiffuseHue, DiffuseSaturation;
var() byte AmbientBrightness, AmbientHue, AmbientSaturation;

defaultproperties
{
    Alpha=255
    DiffuseBrightness=255
    DiffuseSaturation=255
    AmbientBrightness=255
    AmbientSaturation=255
}