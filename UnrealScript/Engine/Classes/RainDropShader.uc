//=============================================================================
// RainDropShader: rain drop shader for Procedural Texture
//=============================================================================
class RainDropShader extends ProceduralShader
	native
	editinlinenew
	hidecategories(Object);

struct native RainDrop
{
	var float	PosX, PosY;
	var float	Size;
	var float	Age;
	var INT		Type;
};

var () Texture	BaseTexture;
var () int		FramesU;
var () int		FramesV;
var () range	RainDropSize;
var () range	Lifetime;
var () int		MaxRainDropCount;
var	int			TargetRainDropCount;
var float		LastUpdateTime;

var transient int				ActiveRainDropCount;
var transient array<RainDrop>	RainDrops;

defaultproperties
{
    MaxRainDropCount=20
    TargetRainDropCount=20
}