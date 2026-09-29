class SCX_BSP_basic_material extends RenderedMaterial
	Obsolete
	editinlinenew
	native;

var() editinlineuse Material Base;
var() editinlineuse Material Normal;
var() editinlineuse Material SpecularMask;
var() byte DiffuseSpecularMaskMapFactor;
var() byte DiffuseSpecularMaskLevel;
var() byte SpecularExponentMapFactor;
var() byte SpecularExponentLevel;
var() byte SpecularMaskMapFactor;
var() byte SpecularMaskLevel;
var(MaskWeight) byte SpecularMaskMapFactorR,
				     SpecularMaskMapFactorG,
				     SpecularMaskMapFactorB,
				     SpecularMaskExpMapFactorA;
var(SpecularColor) byte SpecularBrightness, SpecularHue, SpecularSaturation;

defaultproperties
{
    DiffuseSpecularMaskMapFactor=64
    DiffuseSpecularMaskLevel=255
    SpecularExponentLevel=255
    SpecularMaskMapFactor=128
    SpecularMaskMapFactorR=255
    SpecularBrightness=255
    SpecularSaturation=255
}