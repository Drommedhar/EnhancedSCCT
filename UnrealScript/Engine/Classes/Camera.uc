//=============================================================================
// A camera, used in UnrealEd.
//=============================================================================
class Camera extends PlayerController
	native;

// Sprite.
#exec Texture Import File=Textures\S_Camera.pcx Name=S_Camera Mips=Off MASKED=1 NOCONSOLE

defaultproperties
{
    Location=(X=-500.0000000,Y=-300.0000000,Z=300.0000000)
    bDirectional=true
    CollisionRadius=16.0000000
    CollisionHeight=39.0000000
    Texture=Texture'Engine.S_Camera'
}