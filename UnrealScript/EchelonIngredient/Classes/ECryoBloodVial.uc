class ECryoBloodVial extends EInventoryItem
	dependsOn(ECryoTank)
	native;

var() eBloodType	eMonkeyBloodType;

function PostBeginPlay()
{
	Super.PostBeginPlay();
	Interaction.SetCollision(false);
}

function Trigger( actor Other, pawn EventInstigator,optional  Name EventID  )
{
	if( EventID == 'Activate' )
	{
		bHidden = false;
		Interaction.SetCollision(true);
	}
	else
		Super.Trigger(Other, EventInstigator, EventID);
}

function bool CanAddThisItem( EInventoryItem ItemToAdd )
{
	return ItemToAdd == self;
}

event SetDefaults()
{
	if(StaticMesh == None || StaticMesh.Name == 'g_o')
		SetStaticMesh(StaticMesh(DynamicLoadObject("03_ChemBunker_obj.Electronics.MonkeyBloodSample_00_CHB", class'StaticMesh')));
}

defaultproperties
{
    ItemName="CryoBloodVial"
    Category=CAT_PERMANENT
    bHidden=True
}
