class SCX_thermalvision_material extends RenderedMaterial
	editinlinenew
	native;

var Material	BaseMaterial;
var float		SideFadeIntensity;
var float		ThermalOpacity;
var float		fThermalFar;
var float		fThermalNear;
var bool		bZWrite;
var bool		bFadeWithAlpha;
var bool		bUseTexAlpha;

defaultproperties
{
    bZWrite=True
}