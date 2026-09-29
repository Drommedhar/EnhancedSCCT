class SCX_ALL_unlit_material extends RenderedMaterial
	Obsolete
	editinlinenew
	native;

var() editinlineuse Material Base;
var() bool bIsTransparent;
var(Color) byte Alpha, Brightness, Hue, Saturation;

var() enum EGlowType
{
	GT_None,
	GT_Incandescent,
	GT_Fluorescent,
	GT_Sodium,
	GT_IndirectDayLight,
	GT_DirectDayLight,
} GlowType;

defaultproperties
{
    Alpha=255
    Brightness=255
    Saturation=255
}