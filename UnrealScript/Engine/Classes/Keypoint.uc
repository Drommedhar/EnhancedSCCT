//=============================================================================
// Keypoint, the base class of invisible actors which mark things.
//=============================================================================
class Keypoint extends Actor
	abstract
	placeable
	native;

// Sprite.
#exec Texture Import File=Textures\Keypoint.pcx Name=S_Keypoint Mips=Off MASKED=1 NOCONSOLE

defaultproperties
{
    bStatic=true
    bHidden=true
    CollisionRadius=10.0000000
    CollisionHeight=10.0000000
    Texture=Texture'Engine.S_Keypoint'
}