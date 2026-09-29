class SCX_unlit_material extends RenderedMaterial
	editinlinenew
	native;

enum ELightingMode
{
	Lighting_None,
	Lighting_Vertex,
};

var() editinlineuse Texture Base;
var(TextureTransform) editinline TexTransform BaseTransform;

var() byte Alpha;
var() EBlendingMode BlendingMode;
var() ELightingMode LightingMode;
var() byte Brightness, Hue, Saturation;

defaultproperties
{
    Alpha=255
    Brightness=255
    Saturation=255
}