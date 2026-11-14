class Light extends Actor
	hideCategories(CollFlag, Collision, EchelonModifier, Havok, Interaction, LightList, Sound, Surface, Wind)
	placeable
	native;

#exec Texture Import File=Textures\S_Light.pcx		Name=S_Light Mips=Off MASKED=1 NOCONSOLE
#exec Texture Import File=Textures\Echelon\S_LightSpot.pcx  Name=S_LightSpot Mips=Off MASKED=1 NOCONSOLE
#exec Texture Import File=Textures\Echelon\S_LightOmniP.pcx Name=S_LightOmniP Mips=Off MASKED=1 NOCONSOLE
#exec Texture Import File=Textures\Echelon\S_LightSpotP.pcx Name=S_LightSpotP Mips=Off MASKED=1 NOCONSOLE
#exec Texture Import File=Textures\Echelon\ChooseLight.tga  Name=S_LightChoosed Mips=Off MASKED=1 NOCONSOLE
#exec Texture Import File=Textures\Echelon\S_LightOmni_ALL.pcx Name=S_LightOmni_ALL Mips=Off MASKED=1 NOCONSOLE
#exec Texture Import File=Textures\Echelon\S_LightOmni_PRT.pcx Name=S_LightOmni_PRT Mips=Off MASKED=1 NOCONSOLE
#exec Texture Import File=Textures\Echelon\S_LightOmni_CHR.pcx Name=S_LightOmni_CHR Mips=Off MASKED=1 NOCONSOLE
#exec Texture Import File=Textures\Echelon\S_LightOmni_NCHR.pcx Name=S_LightOmni_NCHR Mips=Off MASKED=1 NOCONSOLE
#exec Texture Import File=Textures\Echelon\S_LightOmni_SS.pcx Name=S_LightOmni_SS Mips=Off MASKED=1 NOCONSOLE
#exec Texture Import File=Textures\Echelon\S_LightSpot_ALL.pcx Name=S_LightSpot_ALL Mips=Off MASKED=1 NOCONSOLE
#exec Texture Import File=Textures\Echelon\S_LightSpot_PRT.pcx Name=S_LightSpot_PRT Mips=Off MASKED=1 NOCONSOLE
#exec Texture Import File=Textures\Echelon\S_LightSpot_CHR.pcx Name=S_LightSpot_CHR Mips=Off MASKED=1 NOCONSOLE
#exec Texture Import File=Textures\Echelon\S_LightSpot_NCHR.pcx Name=S_LightSpot_NCHR Mips=Off MASKED=1 NOCONSOLE
#exec Texture Import File=Textures\Echelon\S_LightSpot_SS.pcx Name=S_LightSpot_SS Mips=Off MASKED=1 NOCONSOLE

var(Lighting) byte
	LightRadius,
	LightPeriod,
	LightPhase,
	FlickerMinIntensity,
	LightCone,
	ShadowMapScaling,
	VolumeBrightness,
	VolumeRadius,
	VolumeFog;

var(Lighting) float
	TurnOffDistance,
	TurnOffDistancePercentageFadeIn,
	ShadowsTurnOffStart,
	ShadowsTurnOffDistance,
	SpotNearWidth,
	SpotNearHeight,
	SpotCenterZ,
	DiffuseRadius,
	SpecularRadius;



var(Lighting) enum ELightType
{
	LT_None,
	LT_Steady,
	LT_Flicker
} LightType;

var(Lighting) Texture SpotTexture;
var(Lighting) StaticMesh SpotVolume;
var(Lighting) float ShadowBiasOffset, ShadowBiasSlopeScale;
var(Lighting) bool bCastShadows;
var(Lighting) bool bEnableSpecular;
var(Lighting) bool bEnableSpecularSpotRain;

var(Lighting) enum ELightEffect
{
	LE_Omni,							// IMPACT: LIGHTMAP + VERTEX LIGHTING
	LE_Spotlight,						// IDEM
	LE_EPP_Omni,						// IMPACT: PER PIXEL LIGHT
	LE_EPP_Spotlight,					// IDEM
	LE_PS2_ShadowSpotlight,
} LightEffect;

var(Lighting) enum ELightSet
{
	LS_All,
	LS_Characters,
	LS_NonCharacters,
	LS_Particles,
	LS_Selective
} LightSet;

var(Lighting) bool		bForceLightInclusion;
var(EchelonHeat) bool		bOwnZoneThermalLighting;
var(Lighting) ZoneInfo  ZoneList[4];
var bool bHasZoneList;
var(Lighting) bool      RelevantToAI;

var(LightColor) byte
	LightBrightness,
	LightHue,
	LightSaturation;

var(LightColorSpecular) byte
	LightSpecularBrightness,
	LightSpecularHue,
	LightSpecularSaturation;
var(LightColorSpecular) bool        bIndependentSpecularColor;

var(LightBeamVolumeProperties) bool				UsesSpotLightBeam;
var(LightBeamVolumeProperties) const StaticMesh	VolumeLightMesh;
var(LightBeamVolumeProperties) float 			VolumeTotalFalloffScale;
var(LightBeamVolumeProperties) byte				VolumeInitialAlpha;

var float MaxDistance;

var(Lighting) float VisibilityIntensityHack;

struct RenderLightInfo
{
	var INT	     type;
	var Vector	 Origin;
	var Vector	 Direction;
	var Vector	 Diffuse;
	var FLOAT    Range;
	var FLOAT	 ConstantAttenuation;
	var FLOAT	 LinearAttenuation;
	var FLOAT	 QuadraticAttenuation;
	var FLOAT	 Theta;
	var FLOAT	 Phi;
	var FLOAT	 Falloff;
	var INT 	 BindToTexture;
	var Actor	 LightActor;		// To extract other relevant info
};

var notextexport array<int>  LightLeaves;					// BSP leaves this light actor affects.

struct CacheSurfaceInfo
{
	var int SurfaceIndex;
	var int	Zone;
	var array<INT> Nodes;
};

var notextexport array<CacheSurfaceInfo>  LightNodes;		// BSP surfaces/nodes this light actor affects.

var(LightColor) byte SM3_LightIntensity;
var(LightColorSpecular) byte SM3_LightSpecularIntensity;

defaultproperties
{
    LightRadius=32
    LightPeriod=32
    FlickerMinIntensity=128
    LightCone=128
    VolumeBrightness=64
    TurnOffDistance=2000.000000
    TurnOffDistancePercentageFadeIn=0.900000
    SpotNearWidth=100.000000
    SpotNearHeight=100.000000
    SpotCenterZ=100.000000
    DiffuseRadius=1000.000000
    SpecularRadius=1000.000000
    LightType=LT_Steady
    ShadowBiasOffset=1.000000
    bEnableSpecular=True
    RelevantToAI=True
    LightBrightness=128
    LightSaturation=255
    LightSpecularBrightness=128
    VolumeTotalFalloffScale=1.000000
    VolumeInitialAlpha=255
    VisibilityIntensityHack=1.000000
    SM3_LightIntensity=128
    SM3_LightSpecularIntensity=128
    bStatic=True
    bIsLight=True
    bHidden=True
    bNoDelete=True
    Texture=Texture'Engine.S_Light'
    CollisionRadius=24.000000
    CollisionHeight=24.000000
}
