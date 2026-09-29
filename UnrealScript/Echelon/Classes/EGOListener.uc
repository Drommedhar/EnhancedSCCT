class EGOListener extends Actor
	placeable
	native;

#exec Texture Import File=..\Echelon\Textures\ic_listener.pcx Name=S_GOListener Mips=Off MASKED=0 NOCONSOLE

enum eListenerMomentumSource
{
	GLMS_Real,
	GLMS_Actor,
};

var() name						LinkedObjectsTag;	// Any GameplayObjects with this tag will be added to the list (NOT OPTIMAL)
var() array<EGameplayObject>	LinkedObjects;		// List of object added manually and tagged (OPTIMAL)
var() eListenerMomentumSource	UseMomentumFrom;	// Source for the momentum
var() float						MomentumThreshold;	// Minimum threshold to propagate momentum

native(1270) final function PropagateDamage( vector HitLocation, vector HitNormal, vector Momentum );

function PostBeginPlay()
{
	local EGameplayObject GO;
	
	if( LinkedObjectsTag == '' )
		return;

	foreach DynamicActors( class'EGameplayObject', GO, LinkedObjectsTag )
	{
		LinkedObjects[LinkedObjects.Length+1] = GO;
	}
}

defaultproperties
{
    bHidden=true
    Texture=Texture'Echelon.S_GOListener'
}