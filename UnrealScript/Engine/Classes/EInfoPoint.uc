//=============================================================================
// EInfoPoint
//
//		Marker class used by Level Designers to specify points of interest
//		for AI Non-Player Characters.
//
//		Can be used to specify a series of information:
//			bFocusPoint (look here during investigation)
//			bCoverPoint (take cover here when necessary)
//			bCornerPoint (placed on a corner, AI will use for strategic attacks)
//
//=============================================================================


class EInfoPoint extends Keypoint
	hideCategories(CollFlag, Collision, EchelonHeat, Interaction, LightList, Sound, Surface, Wind)
	native
	placeable;

#exec Texture Import File=..\Engine\Textures\Echelon\p2.bmp Name=IPoint Mips=Off MASKED=1 NOCONSOLE

//Special AI icon
#exec Texture Import File=..\Engine\Textures\ic_AI_flare.pcx Name=ic_AI_flare Mips=Off MASKED=1 NOCONSOLE
#exec Texture Import File=..\Engine\Textures\ic_AI_focus.pcx Name=ic_AI_focus Mips=Off MASKED=1 NOCONSOLE
#exec Texture Import File=..\Engine\Textures\ic_AI_patrouille.pcx Name=ic_AI_patrouille Mips=Off MASKED=1 NOCONSOLE
#exec Texture Import File=..\Engine\Textures\ic_AI_search.pcx Name=ic_AI_search Mips=Off MASKED=1 NOCONSOLE

struct native SearchFocus
{
	var() EInfoPoint	FocusPoint;
	var() bool			bShouldCrouch;
};

var() bool  bIsSearchPoint;
var() bool  bIsFocusPoint;
var() bool  bIsHidePoint;
var() bool	bIsChokePoint;
var() bool	bIsFlarePoint;
var() bool	bIsCinematicPoint;
var() array<SearchFocus> SearchFocusList;
var	  bool	bIsPatrolPoint;
var	  float	NextValidFocusTime;
var	  float NextValidSearchTime;

var		ENavMesh	NMesh;
var		int			iTriIdx;
var		float		WalkDist;

function PostBeginPlay()
{
	Level.AddInfoPoint(self);
}

cpptext
{
#ifndef RETAIL
	virtual void RenderDebug(FLevelSceneNode* SceneNode, FRenderInterface* RI);
#endif
	virtual void PostLoad();
	void PostEditChange();
	void PostScriptDestroyed();

	void RemoveReferences(AEInfoPoint* EInfoPointToRemove);
}

defaultproperties
{
    bIsEInfoPoint=True
    bCollideWhenPlacing=True
    bDirectional=True
    Texture=Texture'Engine.IPoint'
}