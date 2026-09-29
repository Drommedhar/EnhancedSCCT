class SCX_water_material extends RenderedMaterial
	editinlinenew
	native;

var() editinlineuse Texture Refraction;
var() editinlineuse Texture Environment;
var() byte					WaterBrightness;
var() byte					WaterHue;
var() byte					WaterSaturation;
var() byte					RefrBrightness;
var() byte					RefrHue;
var() byte					RefrSaturation;
var() byte					EnvBrightness;
var() byte					EnvHue;
var() byte					EnvSaturation;
var() byte					Fresnel;
var() float					RefrDepth;
var() float					RefrAttenuation;
var() float					RefrTexSize;
var transient int					m_patchSet;
var transient EOceanWaterInfo		m_oceanwater_info;
var transient Vector				m_Min;
var transient Vector				m_Max;
var transient float					fThermalFar;
var transient float					fThermalNear;
var transient bool					m_bWireFrame;

defaultproperties
{
    RefrBrightness=50
    RefrHue=150
    RefrSaturation=128
    EnvBrightness=128
    EnvSaturation=255
    Fresnel=100
    RefrDepth=200.0000000
    RefrAttenuation=500.0000000
    RefrTexSize=1000.0000000
}