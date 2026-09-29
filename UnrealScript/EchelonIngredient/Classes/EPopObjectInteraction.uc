class EPopObjectInteraction extends EInteractObject
	NoAutoLoad // make sure pop object interaction are only loaded if a pop gameplay object is in the map
	native;

var Controller		InteractionController;
var vector			ViewRelativeLocation;
var rotator			ViewRelativeRotation;
var EGameplayObject	PopObject;
var eObjectType		PopObjectType;
var bool			bNoReturnFromState;

cpptext
{
	virtual void PostBeginPlay();
	virtual void InitInteract( AController *instigator, BYTE actionIdx );
	virtual void PostInteract( AController *instigator );
	virtual UBOOL KeyEvent( const FString &key, EInputAction action, FLOAT delta, INT iKey, UBOOL bAuto );
}

defaultproperties
{
    iPriority=3000
}