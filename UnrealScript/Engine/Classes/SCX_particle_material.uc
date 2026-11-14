class SCX_particle_material extends RenderedMaterial
	editinlinenew
	native;

var() EBlendingMode	DrawStyle;
var() editinlineuse Texture Base;
var(TextureTransform) editinline TexTransform BaseTransform;
var() editinlineuse Texture Normal;
var() byte  LightingTranslucency;
var() byte	AlphaRef;
var() bool	AlphaTest;
var() bool	ZTest;
var() bool	ZWrite;
var() bool	BlendBetweenSubdivisions;
var() bool	UseRandomSubdivision;
var float BrightnessFactor;

defaultproperties
{
    LightingTranslucency=255
    AlphaTest=True
    ZTest=True
    BrightnessFactor=1.0000000
}