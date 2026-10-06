//=============================================================================
// Canvas: A drawing canvas.
// This is a built-in Unreal class and it shouldn't be modified.
//
// Notes.
//   To determine size of a drawable object, set Style to STY_None,
//   remember CurX, draw the thing, then inspect CurX and CurYL.
//=============================================================================
class Canvas extends Object
	native
	noexport;

// ***********************************************************************************************
// * BEGIN UBI MODIF 
// * fschelling (23 mar 2002)
// ***********************************************************************************************
#exec Font IMPORT NAME=ETextFont        FILE="..\Data\Textures\Font\txt_integration.pcx" NORETAIL
#exec Font IMPORT NAME=ETitleFont       FILE="..\Data\Textures\Font\titre_regular_integration.pcx" NORETAIL
//#exec Font IMPORT NAME=ETitleBoldFont   FILE="..\Data\Textures\Font\titre_bold_integration.pcx"
//#exec Font IMPORT NAME=EHUDFont         FILE="..\Data\Textures\Font\txt_hud.pcx"
//#exec new TrueTypeFontFactory Name=Verdana FontName="Verdana" Height=12 AntiAlias=1 CharactersPerPage=64
//#exec Font IMPORT NAME=EMissionFont     FILE="..\Data\Textures\Font\txt_mission.pcx"

//var Font ETextFont, ETitleFont, ETitleBoldFont, EHUDFont, Verdana, EMissionFont;
var Font ETextFont, ETitleFont;
var bool bDrawTile;
// ***********************************************************************************************
// * END UBI MODIF 
// * fschelling (23 mar 2002)
// ***********************************************************************************************

// Modifiable properties.
var font    Font;            // Font for DrawText.
var float   SpaceX, SpaceY;  // Spacing for after Draw*.
var float   OrgX, OrgY;      // Origin for drawing.
var float   ClipX, ClipY;    // Bottom right clipping region.
var float   CurX, CurY;      // Current position for drawing.
var float   Z;               // Z location. 1=no screenflash, 2=yes screenflash.
var byte    Style;           // Drawing style STY_None means don't draw.
var float   CurYL;           // Largest Y size since DrawText.
var color   DrawColor;       // Color for drawing.
var bool    bCenter;         // Whether to center the text.
var bool    bNoSmooth;       // Don't bilinear filter.
var const int SizeX, SizeY;  // Zero-based actual dimensions.

// Stock fonts.
var font SmallFont;          // Small system font.
var font MedFont;           // Medium system font.

// Internal.
var const viewport Viewport;        // Viewport that owns the canvas.
var const int  padding_canvas;      // canvas.

// Bink video playback data.
var INT     m_hBink;
var BOOL    m_bPlaying;
var INT     m_iPosX;
var INT     m_iPosY;
var bool	m_bLoopVideo;
var int     m_bLoopAtLastFrame;
var int		m_pVideoFunctor;

// native functions.
native(464) final function StrLen( coerce string String, out float XL, out float YL );
native(465) final function DrawText( coerce string Text, optional bool CR);
native(466) final function DrawTile( material Mat, float XL, float YL, float U, float V, float UL, float VL );
native(467) final function DrawActor( Actor A, bool WireFrame, optional bool ClearZ, optional float DisplayFOV );
native(468) final function DrawTileClipped( Material Mat, float XL, float YL, float U, float V, float UL, float VL );
native(469) final function DrawTextClipped( coerce string Text, optional bool bCheckHotKey );
native(470) final function TextSize( coerce string String, out float XL, out float YL );
native(480) final function DrawPortal( int X, int Y, int Width, int Height, actor CamActor, vector CamLocation, rotator CamRotation, optional int FOV, optional bool ClearZ );

// get the good native functions ID
native(481) final function VideoOpen(string Name, INT bDisplayDoubleSize, bool StopSound, optional bool bSurround );
native(482) final function VideoClose();
native(483) final function VideoPlay(INT iPosX, INT iPosY, INT bCentered);
native(484) final function VideoStop();
native(485) final function VideoGotoFrame( int iFrame );
// ***********************************************************************************************
// * BEGIN UBI MODIF 
// * fschelling (19 mar 2002)
// * Purpose : 
// ***********************************************************************************************
native(1312) final function SetPos( float X, float Y );
native(1313) final function SetOrigin( float X, float Y );
native(1314) final function SetClip( float X, float Y );
native(1315) final function SetDrawColor(byte R, byte G, byte B, optional byte A);
// ***********************************************************************************************
// * END UBI MODIF 
// * fschelling (19 mar 2002)
// ***********************************************************************************************

// UnrealScript functions.
event Reset()
{
	Font        = Default.Font;
	SpaceX      = Default.SpaceX;
	SpaceY      = Default.SpaceY;
	OrgX        = Default.OrgX;
	OrgY        = Default.OrgY;
	CurX        = Default.CurX;
	CurY        = Default.CurY;
	Style       = Default.Style;
	DrawColor   = Default.DrawColor;
	CurYL       = Default.CurYL;
	bCenter     = false;
	bNoSmooth   = false;
	Z           = 1.0;
}

final function DrawPattern( texture Tex, float XL, float YL, float Scale )
{
	DrawTile( Tex, XL, YL, (CurX-OrgX)*Scale, (CurY-OrgY)*Scale, XL*Scale, YL*Scale );
}
final function DrawIcon( texture Tex, float Scale )
{
	if ( Tex != None )
		DrawTile( Tex, Tex.USize*Scale, Tex.VSize*Scale, 0, 0, Tex.USize, Tex.VSize );
}
final function DrawRect( texture Tex, float RectX, float RectY )
{
	DrawTile( Tex, RectX, RectY, 0, 0, Tex.USize, Tex.VSize );
}

static final function Color MakeColor(byte R, byte G, byte B, optional byte A)
{
	local Color C;
	
	C.R = R;
	C.G = G;
	C.B = B;
	if ( A == 0 )
		A = 255;
	C.A = A;
	return C;
}

defaultproperties
{
    ETextFont=Font'Engine.ETextFont'
    ETitleFont=Font'Engine.ETitleFont'
    bDrawTile=true
    Z=1.0000000
    Style=1
    DrawColor=(R=127,G=127,B=127,A=255)
    SmallFont=Font'Engine.SmallFont'
    MedFont=Font'Engine.MediumFont'
}