//=============================================================================
// Player start location.
//=============================================================================
class PlayerStart extends NavigationPoint 
	placeable
	native;

var(Multiplayer)  int		spotID;	/* only used when more than 2 players */

#exec Texture Import File=Textures\S_Player.pcx Name=S_Player Mips=Off MASKED=1 NOCONSOLE

defaultproperties
{
    spotID=1
    bDirectional=true
    CollisionRadius=40.0000000
    CollisionHeight=88.0000000
    Texture=Texture'Engine.S_Player'
}