class EReviveSyringe extends EInventoryItem;
 
#exec OBJ LOAD FILE=..\Sounds\Interface.uax
#exec OBJ LOAD FILE=..\Sounds\SCX_Explosif.uax

function Select( EInventory Inv )
{
	Super.Select(Inv);
	EPlayerController(Controller).ePawn.PlaySound(Sound'Interface.Play_FisherEquipFragGrenade', SLOT_Interface);	// temporary
}

state s_Selected 
{
	function BeginState()
	{
		Super.BeginState();
		bHidden = false;
	}
}

defaultproperties
{
    ItemName="ReviveSyringe"
    bShareable=true
    StaticMesh=StaticMesh'Ingredients_obj.Equipment_SAM.revive_syringe'
    CollisionRadius=4.0000000
    CollisionHeight=2.0000000
}