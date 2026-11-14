class EShetlandDoor extends EAnimatedObject;

var() ePawn	Shetland;
var() actor	ShetlandPlaceHolder;
var() name	ShetlandPattern, ShetlandLabel;

function PostBeginPlay()
{
	Super.PostBeginPlay();
	if (Shetland != None)
		SetOwner(Shetland);
	if (ShetlandPlaceHolder != None)
		ShetlandPlaceHolder.SetLocation(ToWorld(vect(15.696, 270.779, 0)));
}

defaultproperties
{
    TriggeredAnimations(0)="LC10StAlNt2_door_anim"
    AttachList(0)=(AttachedActor=None,AttachBone="Bone01",AttachRelativeLocation=(X=0.000000,Y=0.000000,Z=0.000000),AttachRelativeRotation=(Pitch=0,Yaw=32767,Roll=16383))
    Mesh=SkeletalMesh'Ingredients_skel.LC10_door'
    InteractionClass=Class'EchelonIngredient.EShetlandDoorInteraction'
}
