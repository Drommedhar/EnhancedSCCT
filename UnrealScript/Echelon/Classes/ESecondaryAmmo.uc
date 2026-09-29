class ESecondaryAmmo extends EInventoryItem
	native
	abstract;

enum eSecAmmoType
{
	ESECT_HighVelocity,
	ESECT_LowVelocity,
};

var EMainGun		OwnerGun;
var eSecAmmoType	eAmmoType;

//------------------------------------------------------------------------
// Description		
//		Do own treatment when equipped as current item
//------------------------------------------------------------------------
function Select( EInventory Inv )
{
	Super.Select(Inv);

	if( EMainGun(Inv.BackPackPrimSelectedItem) != None )
	{
		OwnerGun = EMainGun(Inv.BackPackPrimSelectedItem);
		OwnerGun.Link(self);
	}
	// If a secondary ammo is selected, force maingun selection
	else
	{
		//Log("Choosing a sec ammo and force EMainGun to be selected");
		Inv.SetSelectedItem(Inv.GetItemByClass('EMainGun'));
	}
}

//------------------------------------------------------------------------
// Description		
//		Weapon has been put away / deselected
//------------------------------------------------------------------------
function UnSelect( EInventory Inv, bool bSameClass )
{
	Super.UnSelect(Inv, bSameClass);

	if( OwnerGun != None && !bSameClass )
		OwnerGun.Link(None);
}

function ProcessUseItem()
{
	Super.ProcessUseItem();
	OwnerGun = None;
}

// this is called for ammotype ESECT_HighVelocity
event AmmoContact( vector HitDirection, vector HitNormal, actor Hit )
{
	bHidden = false;
}

function rotator GetStillRotation( vector HitNormal )
{
	return FindSlopeRotation(HitNormal, Rotation);
}

state s_Inventory
{
	function EndState()
	{
		Super.EndState();
		bHidden = true; // No unhide
	}
}

cpptext
{
	virtual UBOOL AmmoContact( const FVector &hitDirection, const FVector &hitNormal, UBOOL bInvalidShot, AActor *hit );
}

defaultproperties
{
    Category=CAT_MAINGUN
    PackQuantity=3
    bEquipable=False
    CollisionRadius=1.000000
    CollisionHeight=1.000000
}
