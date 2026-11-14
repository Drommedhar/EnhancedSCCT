//=============================================================================
// NavMeshActor.
// An actor that is not drawn and used only for Editing
//=============================================================================

class NavMeshActor extends StaticMeshActor
	native
	placeable;

var()	array<actor>	IgnoredBlockingActor;
var		ENavMesh		NavMesh;
var		bool			bIntenseVerification;


native(2224) final function ChangeTriangleState(int idx, bool bEnabled);//UBI MODIF adesjardins (11 août 2003)

function PostBeginPlay()
{
	Level.NavMeshs[Level.NavMeshs.length] = self;
}

cpptext
{
	virtual void PostScriptDestroyed();
	virtual void PostLoad();
	virtual void CheckForErrors();

#ifndef RETAIL
	virtual void RenderDebug(FLevelSceneNode* SceneNode, FRenderInterface* RI);
#endif

	virtual INT IsBlockedBy( const AActor* Other, DWORD TraceFlags ) const;
    void GetLeaves(TArray<INT> &_leaves);
    void GetZones(TArray<INT> &_zones);
    void GetZones(FZoneBits &_zones);
}

defaultproperties
{
    bIntenseVerification=True
    bUseVertexLighting=False
    bIsNavMesh=True
    bIsCollisionMesh=True
    bHidden=True
    bForceOwnZoneVisibility=False
    bIsStreamable=False
    bUnlit=True
    bShadowCaster=False
    ColFlagProj=ECF_None
    ColFlagNPCShot=ECF_None
    ColFlagNPCVision=ECF_None
}
