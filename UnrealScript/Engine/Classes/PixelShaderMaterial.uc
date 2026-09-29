class PixelShaderMaterial extends RenderedMaterial
	editinlinenew
	native;

var() editinlineuse Material Base;
var() editinlineuse Material Normal;
var() editinlineuse Material Mask;
var() editinlineuse Material Specular;

var() enum EShaderType
{
	ST_General,
	ST_ThinReflective,
	ST_Plastic,
	ST_Metal,
} ShaderType;

var() BYTE SpecularGlobalIntensity;
var() BYTE DiffuseGlobalIntensity;
var() BYTE SpecularNFactor;
var() BYTE NormalMappingStrength;
var() BYTE FresnelMinReflection;
var() BYTE FresnelMaxReflection;
var() BYTE FresnelExponentialCurve;

defaultproperties
{
    SpecularGlobalIntensity=1
    DiffuseGlobalIntensity=1
    SpecularNFactor=1
    NormalMappingStrength=1
    FresnelMaxReflection=1
    FresnelExponentialCurve=1
}