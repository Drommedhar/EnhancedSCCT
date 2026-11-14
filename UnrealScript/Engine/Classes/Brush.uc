//=============================================================================
// The brush class.
// This is a built-in Unreal class and it shouldn't be modified.
//=============================================================================
class Brush extends Actor
	hideCategories(Display, EchelonHeat, Havok, Interaction, Surface, Wind)
	native;

//-----------------------------------------------------------------------------
// Variables.

// CSG operation performed in editor.
var() enum ECsgOper
{
	CSG_Active,			// Active brush.
	CSG_Add,			// Add to world.
	CSG_Subtract,		// Subtract from world.
	CSG_Intersect,		// Form from intersection with world.
	CSG_Deintersect,	// Form from negative intersection with world.
} CsgOper;

// Outdated.
var const object UnusedLightMesh;
var vector  PostPivot;

// Scaling.
// Outdated : these are only here to allow the "ucc mapconvert" commandlet to work.
//            They are NOT used by the engine/editor for anything else.
var scale MainScale;
var scale PostScale;
var scale TempScale;

// Information.
var() color BrushColor;
var() int	PolyFlags;
var() bool  bColored;
var   bool  bClosed;        // can be flagged as closed when brush is a portal
var   Coords WorldCoords;

defaultproperties
{
    MainScale=(Scale=(X=1.000000,Y=1.000000,Z=1.000000))
    PostScale=(Scale=(X=1.000000,Y=1.000000,Z=1.000000))
    TempScale=(Scale=(X=1.000000,Y=1.000000,Z=1.000000))
    bStatic=True
    bHidden=True
    bNoDelete=True
    bEdShouldSnap=True
    DrawType=DT_Brush
}
