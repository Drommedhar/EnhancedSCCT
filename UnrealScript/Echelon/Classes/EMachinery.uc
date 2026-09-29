class EMachinery extends EWeapon
		native
		abstract;

struct native sMachineAnimSet
{
	var() name animMiddle;
	var() name animLeft;
	var() name animRight;
	var() name animUp;
	var() name animDown;
};

var(Machinery) name				animEnter, animExit;
var(Machinery) sMachineAnimSet	WaitSet, FiringSet;

cpptext
{
	void GovernMove( AEPawn *pawn, const AActor *target );
}

defaultproperties
{
    BulletInfos(0)=(Damage=100,Impulse=50)
    BulletInfos(1)=(Damage=2000,Impulse=1000)
    BulletInfos(2)=(Damage=75,Impulse=50)
    BulletInfos(3)=(DType=DM_Electrocution)
}
