////////////////////////////////////////////////////////////////////////////////////////////////////////////
//
// Name: Basic Item Inventory
//
// Description: 
//
////////////////////////////////////////////////////////////////////////////////////////////////////////////
class EInventoryItem extends EGamePlayObject dependson(EInventory)
	placeable
	abstract
	NoUniqueName
	native;

// Useful for cams & scope
const REN_DynLight		= 5;
const REN_ThermalVision = 10;
const REN_NightVision	= 11;

var	string					ItemName;	
var	const eInvCategory		Category;
var(Inventory) int			Quantity;
var(Inventory) const int	PackQuantity;
var	const bool				bEquipable;						// Exception on Secondary ammo

var name					PrevAttachmentBone;
var float					PrevAttachmentAlpha;

var	Controller				Controller;
var bool					bShareable;

//------------------------------------------------------------------------
// Description		
//		Do own treatment when equipped as current item
//------------------------------------------------------------------------
event Select( EInventory Inv )
{
	GotoState('s_Selected');
}

//------------------------------------------------------------------------
// Description		
//		Weapon has been put away / deselected
//------------------------------------------------------------------------
event UnSelect( EInventory Inv, bool bSameClass )
{
	if( GetStateName() == 's_Selected' )
		GotoState('s_Inventory');
}

//------------------------------------------------------------------------
// Description		
//		Called to Use the item
//------------------------------------------------------------------------
event UseItem()
{
	Use();
}

//------------------------------------------------------------------------
// Description
//		Kill old Controller variable -- if it was in the old Controller's
//		inventory, remove the item from that inventory.
//------------------------------------------------------------------------
function ResetController()
{
	Controller = none;
}

//------------------------------------------------------------------------
// Description		
//		Set Controller plus bas class processing
//------------------------------------------------------------------------
function bool NotifyPickup( Controller Instigator )
{
	local EInventory Inv;
    local string szSection;
	Inv = EPawn(Instigator.Pawn).FullInventory;

	ResetController();
	
	// Controller needs to be set before going into s_Selected
	Controller = Instigator;
	if( Controller == None )
		Log(self$" ERROR: EInventoryItem should always have an owner controller.");
	
	if( Controller.bIsPlayer )
    {
        szSection = Caps(ItemName);
		EPlayerController(Controller).SendTransmissionMessage(Localize(szSection, "Name", "Localization\\Equipments") $ Localize("Transmission", "PickUp", "Localization\\HUD"), TR_NONE);
    }

	// Add to inventory
	Add(Instigator, Instigator, Inv);

	return true; // no go in hand
}

//------------------------------------------------------------------------
// Description		
//		Called from inventory only 
//------------------------------------------------------------------------
event bool CanAddThisItem( EInventoryItem ItemToAdd )
{
	return true;
}

function Throw(Controller Thrower, vector ThrowVelocity)
{
	Super.Throw(Thrower, ThrowVelocity);

	// If an inventory item goes to flying mode, it's because it's been
	// thrown in the air from a pawn, so we gotta remove 1 from the inventory.
	ProcessUseItem();
}

function NotifyThrow( bool bStart )
{
	bHidden = !bStart;
}

//------------------------------------------------------------------------
// Description		
//		Called from any item when needs to remove from inventory
//------------------------------------------------------------------------
event ProcessUseItem()
{
	local EInventory		Inv;
	local EInventoryItem	NextItem;

	// May go into flying mode from an explosion when on ground.
	if( Controller == None )
		return;

	Inv = EPawn(Controller.Pawn).FullInventory;
	
	// Remove it from inventory
	Inv.RemoveItem(self,1);
	
	// Equip the next one
	NextItem = Inv.GetItemByClass(self.class.name);
	// Even if None, EPC will take care to fall back on any available weapon
	Inv.SetSelectedItem(NextItem);
}

//------------------------------------------------------------------------
// Description		
//		Sent from Inventory when added successfully
//------------------------------------------------------------------------
event AddedToInventory()
{
	GotoState('s_Inventory');
}

//------------------------------------------------------------------------
// Description		
//		Sent when removed from inventory
//------------------------------------------------------------------------
event RemovedFromInventory()
{
	if( Controller != None && Controller.bIsPlayer )
		EPlayerController(Controller).NotifyLostInventoryItem(self);
}

// Do nothing
function BaseChange();

//------------------------------------------------------------------------
// Description		
//		Wrapper to put and item into an inventory, link to its owner and set its controller
//		Controller and Owner might not be the same (see EGameplayObject owns an Inventory)
//------------------------------------------------------------------------
function Add( Actor NewOwner, Controller NewController, EInventory Inventory )
{
	// Set its Owner .. not necessary anymore
	if( NewOwner != None )
		SetOwner(NewOwner);

	// Set Controller to process specific message to pawn/controller
	ResetController();
	if( NewController != None )
		Controller = NewController;

	// Add to Inventory
	if( Inventory == None )
		Log(self@"Problem in EInventoryItem::Add inventory == None");

	Inventory.AddInventoryItem(self);
}

// ----------------------------------------------------------------------
// state s_Pickup
// ----------------------------------------------------------------------
state s_Pickup
{
	function BeginState()
	{
		SetOwner(None);
		ResetController();
		
		// Give interaction
		ResetInteraction();
		if(InteractionClass != None)
			Interaction = Spawn(InteractionClass,self);

		// turn on collision
		SetCollision(true);

		bHidden			= false;
		bCollides	= true;

		SetPhysics(PHYS_Falling);
	}
}

// ----------------------------------------------------------------------
// state s_Inventory
// ----------------------------------------------------------------------
state s_Inventory
{
	function BeginState()
	{
		// Checks
		if( Controller == None )
			Log(self$" ERROR: has no Controller");

		if( Owner == None )
			Log(self$" PROBLEM: has no Owner");

		// Inactive, invisible
		ResetInteraction();
		bHidden	= true;

		SetCollision(false);
		bCollides = false;
	}

	function EndState()
	{
		if( !Controller.bIsPlayer )
			bHidden = false;
	}
}

// ----------------------------------------------------------------------
// state s_Selected
// ----------------------------------------------------------------------
state s_Selected {}

//------------------------------------------------------------------------
// Destroy() only when player can't see them anymore
//------------------------------------------------------------------------
state s_Dying
{
	function BeginState()
	{
		local EInventory		Inv;
		local EInventoryItem	NextItem;

		Super.BeginState();

		if( Controller == None )
			return;
		Inv = EPawn(Controller.Pawn).FullInventory;
		Inv.RemoveItem(self,1);
	}
}

cpptext
{
	virtual void CheckForErrors();
	void GetPrevAttachTag(FName &PrevAttachName, FLOAT &PrevAttachAlpha, FLOAT &Speed);
	void SetPrevAttachAlpha(FLOAT NewAttachAlpha);
	void BackupAttachBone();
}

defaultproperties
{
    Category=CAT_ITEMS
    Quantity=1
    PackQuantity=1
    bEquipable=True
    bPickable=True
    bDamageable=False
    bTravel=True
    bIgnoreStasis=True
    bIsStreamable=False
}
