//=============================================================================
// CleanerShader: Cleaner shader for Procedural Texture
//=============================================================================
class CleanerShader extends ProceduralShader
	native
	editinlinenew
	hidecategories(Object);

struct native BrushPos
{
	var INT		BrushType;
	var float	PosX, PosY;
	var float	Orientation;
};

struct native BrushParameters
{
	var() float	SizeX;
	var() float	SizeY;
};

var () Texture	BrushTexture;
var () array<BrushParameters>	BrushTypes;

var transient array<BrushPos>	BrushPositions;
var (CleanMaskTransform) float	PanU;
var (CleanMaskTransform) float	PanV;
var (CleanMaskTransform) float	ScalingU;
var (CleanMaskTransform) float	ScalingV;

defaultproperties
{
    ScalingU=1.0000000
    ScalingV=1.0000000
}