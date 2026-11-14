class SCX_glow_material extends RenderedMaterial
	editinlinenew
	native;

var() editinlineuse Texture Base;
var() editinlineuse Texture Volume;
var(TextureTransform) editinline TexTransform GlowTransform;
var(TextureTransform) editinline TexTransform VolumeTransform;
var(TextureTransform) float VolumeHeight;
var() bool bRenderBase;
var() bool bDistanceAmplify;
var() bool bSideFade;
var() byte Brightness, Hue, Saturation;

defaultproperties
{
    VolumeHeight=1.0000000
    bRenderBase=True
    bDistanceAmplify=True
    Brightness=255
    Saturation=255
}