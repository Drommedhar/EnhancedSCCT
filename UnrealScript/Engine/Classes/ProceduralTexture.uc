class ProceduralTexture extends Texture
	editinlinenew
	native;

var()	Color	ClearColor;
var()	INT		TexUSize;
var()	INT		TexVSize;
var()	editinlineuse ProceduralShader	Shader;
var transient INT	ProceduralRenderInterface;
var transient BOOL	bActive;
var transient INT	ViewportWidth;
var transient INT	ViewportHeight;

defaultproperties
{
    ClearColor=(B=255,G=128,R=128,A=255)
    TexUSize=64
    TexVSize=64
    bStreamable=False
    Format=TEXF_RGBA8
    UClampMode=TC_Clamp
    VClampMode=TC_Clamp
    BorderColor=(A=255)
    UBits=6
    VBits=6
    USize=64
    VSize=64
    UClamp=64
    VClamp=64
}
