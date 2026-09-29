class EWeaponAttachment extends EGameplayObject
	native
	notplaceable;

var	EWeapon				Weapon;
var const StaticMesh	AttachMesh;
var const vector		AttachOffset;
var	string				AttachName;

native(2040) final function StepReload( EPlayerController.eReloadStep eStep );

function PostBeginPlay()
{
	Super.PostBeginPlay();
	Weapon = EWeapon(Owner);

	SetStaticMesh(AttachMesh);
	Weapon.ResetAttachment(self, AttachOffset);
}

event FireEffect();
event AdjustScope( EScopeAttachment scope );

// Callback when the reload animation finished
function bool MayReload();

cpptext
{
	virtual UBOOL GetFireEnd( FVector &fireEnd );
	virtual void AltFire();
	virtual void StepReload( eReloadStep eStep ){};
	virtual UBOOL AdjustAccuracy( FLOAT &base, FLOAT &movementMod, FLOAT &returnMod );
}

defaultproperties
{
    bIgnoreStasis=true
    bUseCollision=false
}