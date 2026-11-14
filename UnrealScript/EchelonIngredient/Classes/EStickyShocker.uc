class EStickyShocker extends ESecondaryAmmo
	native;

#exec OBJ LOAD FILE=..\Sounds\FisherEquipement.uax

var sound	ElectrocuteSound;
var float	fWaterPlanZ;
function ProcessUseItem()
{
	Super.ProcessUseItem();
	GotoState('');
	bHidden = false;
}

function Select(EInventory Inv)
{
	Super.Select(Inv);
	EPlayerController(Controller).ePawn.PlaySound(Sound'Interface.Play_FisherEquipSpMunition', SLOT_Interface);
}
cpptext
{
	virtual UBOOL AmmoContact( const FVector &hitDirection, const FVector &hitNormal, UBOOL bInvalidShot, AActor *hit );
}

defaultproperties
{
    ElectrocuteSound=Sound'FisherEquipement.Play_FN2000StickyShocker'
    ItemName="StickyShocker"
    bShareable=True
    bElectricObject=True
    StaticMesh=StaticMesh'Ingredients_obj.Equipment_SAM.20mmShocker_SAM'
    SoundRadiusSaturation=1000.0000000
    CollisionRadius=4.0000000
    CollisionHeight=2.0000000
}