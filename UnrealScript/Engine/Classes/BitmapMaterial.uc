class BitmapMaterial extends RenderedMaterial
	abstract
	native
	noexport;

var(TextureFormat) const editconst enum ETextureFormat
{
	TEXF_P8,
	TEXF_RGBA7,
	TEXF_RGB16,
	TEXF_DXT1,
	TEXF_RGB8,
	TEXF_RGBA8,
	TEXF_NODATA,
	TEXF_DXT3,
	TEXF_DXT5,
	TEXF_G8,
	TEXF_G16,
	
	// [SCXPS2] new texture format, 4-bits texture, Liu Xiao -BEGIN
	TEXF_RRRGGGBBB,
	TEXF_DUDV16,
	TEXF_P4,					//4bit texture support
	TEXT_RGBA32_4,			//4bit IndexColor, 32bit RGBA CLUT
	TEXT_RGBA32_8			//8bit IndexColor, 32bit RGBA CLUT
	// [SCXPS2] new texture format, 4-bits texture, Liu Xiao -END
} Format;

var(Texture) enum ETexClampMode
{
	TC_Wrap,
	TC_Clamp,
	TC_Border,
} UClampMode, VClampMode;

var(Texture) color BorderColor;

var const byte  UBits, VBits;
var const int   USize, VSize;
var(Texture) const int UClamp, VClamp;

var transient int Resource;
var transient int LastCachedFrame;

var (Material) bool bTwoSided;
var bool bUnlit;

var(Texture) const bool bIsHiResTexture;
var(Texture) const Texture LinkedHiResTexture;
