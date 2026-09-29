//=============================================================================
// Material: Abstract material class
// This is a built-in Unreal class and it shouldn't be modified.
//=============================================================================
class Material extends Object
	native
	editinlinenew
	hidecategories(Object)
	//collapsecategories
	noexport;

#exec Texture Import File=Textures\DefaultTexture.pcx NORETAIL

var() editinlineuse Material FallbackMaterial;
var Texture EditorIcon;

var transient Object EditorLayout;
// ***********************************************************************************************
// * BEGIN UBI MODIF dchabot (4 févr. 2002)
// ***********************************************************************************************
var() ESurfaceType SurfaceType;
var() bool bAcceptImpacts;
var(FootStep) bool bLeaveFootStep;
var() bool bClimbable;
var() EBulletSurfaceType BulletSurfType;
var() bool bRenderInEEV;
var(Heat) editinlineuse Material HeatMaterial;

// ***********************************************************************************************
// * END UBI MODIF 
// ***********************************************************************************************

defaultproperties
{
    FallbackMaterial=Texture'Engine.DefaultTexture'
    bAcceptImpacts=True
    BulletSurfType=BST_Concrete
    bRenderInEEV=True
}
