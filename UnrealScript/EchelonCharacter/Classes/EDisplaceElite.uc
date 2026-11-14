//=============================================================================
//
// class EDisplaceElite
//
//
//
//=============================================================================

class EDisplaceElite extends EElite
	placeable;

var StaticMesh			IRConeRedMesh;
var EGameplayObject		IRCone;

function PostBeginPlay()
{
	Super.PostBeginPlay();

	if (IRConeRedMesh == None)
		IRConeRedMesh = StaticMesh(DynamicLoadObject("Ingredients_obj.Sfx.IRConeRed", class'StaticMesh'));


	IRCone				= spawn(class'EGameplayObject', self);
	IRCone.SetCollision(false);
	IRCone.SetStaticMesh(IRConeRedMesh);
	AttachToBone(IRCone, 'BF R Eye', -1, 0);
	IRCone.SetRelativeRotation(rot(16383, 0, 0));
	IRCone.SetRelativeLocation(Vect(0, 0, 8));
	IRCone.SetDrawScale(2.0f);
	IRCone.HeatOpacity = 0;
}

defaultproperties
{
    bUseThermalVision=True
    PawnSampleBrightness(0)=(BoneName="B Head",Brightness=0.000000)
    PawnSampleBrightness(1)=(BoneName="B Spine",Brightness=0.000000)
    PawnSampleBrightness(2)=(BoneName="B Spine1",Brightness=0.000000)
    PawnSampleBrightness(3)=(BoneName="B Spine2",Brightness=0.000000)
    PawnSampleBrightness(4)=(BoneName="B R UpperArm",Brightness=0.000000)
    PawnSampleBrightness(5)=(BoneName="B R Forearm",Brightness=0.000000)
    PawnSampleBrightness(6)=(BoneName="B R Hand",Brightness=0.000000)
    PawnSampleBrightness(7)=(BoneName="B L UpperArm",Brightness=0.000000)
    PawnSampleBrightness(8)=(BoneName="B L Forearm",Brightness=0.000000)
    PawnSampleBrightness(9)=(BoneName="B L Hand",Brightness=0.000000)
    PawnSampleBrightness(10)=(BoneName="B R Thigh",Brightness=0.000000)
    PawnSampleBrightness(11)=(BoneName="B R Calf",Brightness=0.000000)
    PawnSampleBrightness(12)=(BoneName="B R Foot",Brightness=0.000000)
    PawnSampleBrightness(13)=(BoneName="B L Thigh",Brightness=0.000000)
    PawnSampleBrightness(14)=(BoneName="B L Calf",Brightness=0.000000)
    PawnSampleBrightness(15)=(BoneName="B L Foot",Brightness=0.000000)
    m_bIgnoreGas=True
}
