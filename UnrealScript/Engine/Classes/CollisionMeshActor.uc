//=============================================================================
// CollisionMeshActor.
// An actor that is not drawn and used only for NonZeroExtent collision check
//=============================================================================

class CollisionMeshActor extends StaticMeshActor
	native
	placeable;

defaultproperties
{
    bUseVertexLighting=False
    bIsCollisionMesh=True
    bHidden=True
    bUnlit=True
    bShadowCaster=False
    ColFlagPlayer=ECF_Block
    ColFlagHavok=ECF_Block
    ColFlagNPC=ECF_Block
    ColFlagProj=ECF_None
    ColFlagCamera=ECF_Block
    ColFlagNPCShot=ECF_None
    ColFlagNPCVision=ECF_None
    ColFlagEEV=ECF_None
}
