////////////////////////////////////////////////////////////////////////////////////////////////////////////
//
// Name: InteractObject
//
// Description: Basic object for interactions
//
////////////////////////////////////////////////////////////////////////////////////////////////////////////

class EInventory extends Object
	native;

struct native InvItemInfo
{
	var Array<EInventoryItem>	Items;
    var int						SlotId; // LoadOut specifics
};

var Actor						Owner;
var Array<InvItemInfo>			InventoryList;
var EInventoryItem				BackPackPrimSelectedItem;	// MainGun or picked up weapons
var	EInventoryItem				BackPackSecSelectedItem;	// HandGun, devices, extras, etc ...
var EInventoryItem				PreviousEquipedItem;		// Any of the above

enum eInvCategory
{
	CAT_NONE,
	CAT_PERMANENT,
	CAT_MAINGUN,
	CAT_GADGETS,
	CAT_ITEMS,
};

native(1210) final function AddInventoryItem( EInventoryItem Item );
native(1211) final function bool CanAddItem( EInventoryItem Item );
native(1212) final function RemoveItem( EInventoryItem Item, optional int Quantity, optional bool bRemoveAll );
native(1213) final function RemoveAllItems();
native(1214) final function EInventoryItem GetItemByClass( Name ClassName );
native(1215) final function SetSelectedItem( EInventoryItem Item );
native(1216) final function EInventoryItem GetSelectedItem( optional bool bPrimary );
native(1217) final function UnEquipItem( EInventoryItem Item, optional bool bNoUpdate, optional EInventoryItem NewItem );

cpptext
{
	void AddInventoryItem( AEInventoryItem* Item );
	UBOOL CanAddItem( AEInventoryItem* Item );
	void RemoveItem( AEInventoryItem* Item, int Quantity, UBOOL bRemoveAll );
	void RemoveAllItems();
	FInvItemInfo* GetItemInfoByClass( FName ClassName );
	AEInventoryItem* GetItemByClass( FName ClassName );
	UBOOL Possesses( AEInventoryItem *item );

	void AddOneItem( AEInventoryItem* Item, int ListIndex );

	UBOOL IsSelected( AEInventoryItem *item ) const;
	void SetSelectedItem( AEInventoryItem *item );
	AEInventoryItem* GetSelectedItem( const UBOOL &bPrimary=true ) const;
	void UnEquipItem( AEInventoryItem *item, const UBOOL &bNoUpdate=false, AEInventoryItem *newItem=NULL );
	void SetPreviousItem();

	void EmptyInventory();
}


