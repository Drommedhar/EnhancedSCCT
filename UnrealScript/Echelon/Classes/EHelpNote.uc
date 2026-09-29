class EHelpNote extends Actor
	hideCategories(Advanced,AI,CollFlag,Collision,Display,DL,EchelonHeat,EchelonModifier,Events,Havok,Interaction,LightList,Object,Sound,Surface,Wind)
	native
	placeable;

var() string HelpNoteStr;

cpptext
{
#ifndef RETAIL
	virtual void RenderDebug(FLevelSceneNode* SceneNode, FRenderInterface* RI);
#endif
}

defaultproperties
{
    bStatic=true
    bNoDelete=true
    Texture=Texture'Engine.S_Note'
}