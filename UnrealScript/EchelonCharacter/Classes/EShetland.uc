//=============================================================================
//
// class EShetland
//
//
//
//=============================================================================

class EShetland extends EAIGenericNPC
	placeable;

function AnimEnd( int Channel )
{
	if( bInterpolating && Channel == EXTRABASEMOVEMENTCHANNEL )
		AnimBlendToAlpha(EXTRABASEMOVEMENTCHANNEL, 0, 0.1);

	Super.AnimEnd(Channel);
}

defaultproperties
{
    bIsShetland=True
    bIgnoreDamage=True
    bNotAlteringPlayerIdentifiedStats=True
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
}
