class ERainVolume extends Actor 
	noexport
	native
	placeable;
   

struct native WeatherRainProp
{
    var() name              rainWeatherName;
    var() Float			    m_RainThickness;
    var() Material			m_RainMaterial;
    var() Float			    m_RainMatScale;
    var() float             m_transitTime;
    //var() float             m_startupTime;
};

var(RainVolume) Vector			m_RainSize;
var(RainVolume) Float			m_RainFalloff;
var(RainVolume) Float			m_RainFadeScale;
var(RainVolume) Float			m_DistanceToCamera;
var(RainVolume) Float           m_maxDistFromCamera;

var float       m_curThickness;
var float       m_curScale;
var LinInterpol m_thicknessInterpol;
var LinInterpol m_scaleInterpol;

var(RainVolume) int                    m_currentPropIdx;
var(RainVolume) array<WeatherRainProp> m_weatherPropArray; 
var(RainVolume) Bool                   m_clampOutsidePlanes;
var(RainVolume) Bool                   m_dbgDrawRainX;
var(RainVolume) Bool                   m_dbgDrawRainY;
var(RainVolume) Bool                   m_dbgDisplayPlanes;


var native const ERainPrimitive		m_pPrimitive;
var native const Box				m_RainVolume;

defaultproperties
{
    m_RainSize=(X=250.000000,Y=250.000000,Z=450.000000)
    m_RainFadeScale=-1.000000
    m_DistanceToCamera=80.000000
    m_maxDistFromCamera=1000.000000
    m_curThickness=80.000000
    m_curScale=35.000000
    m_weatherPropArray(0)=(m_RainThickness=80.000000,m_RainMatScale=35.000000,m_transitTime=1.000000)
    m_dbgDrawRainX=True
    m_dbgDrawRainY=True
    DrawType=DT_Rain
}
