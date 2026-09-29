class ETextureManager extends Object
	abstract native;

struct native EPos
{
	var float	X;
	var float	Y;
};

struct native ETextureInfo
{
	var string	TextureName;
	var Texture	TextureOwner;
	var EPos	Origin;
	var EPos	Size;
};

var() array<ETextureInfo> ArrayTexture;
var int pixel;

native(1305) final function DrawTileFromManager(ECanvas Canvas, int TextureIndex, float XL, float YL, float U, float V, float UL, float VL);
native(1306) final function GetTextureInfo(int TextureIndex, out Texture TexOwner, out float OriginX, out float OriginY, out float XL, out float YL);
native(1307) final function int GetWidth(int TextureIndex);
native(1308) final function int GetHeight(int TextureIndex);
native(1309) final function int GetOriginX(int TextureIndex);
native(1310) final function int GetOriginY(int TextureIndex);

cpptext
{
	void DrawTileFromManager(UECanvas* Canvas, INT TextureIndex, FLOAT XL, FLOAT YL, FLOAT U, FLOAT V, FLOAT UL, FLOAT VL);
	void GetTextureInfo(INT TextureIndex, UTexture** TexOwner, FLOAT* OriginX, FLOAT* OriginY, FLOAT* XL, FLOAT* YL);
	INT  GetHeight(INT TextureIndex);
	INT  GetWidth(INT TextureIndex);
	INT  GetOriginX(INT TextureIndex);
	INT  GetOriginY(INT TextureIndex);
}
