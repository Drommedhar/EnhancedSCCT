class RenderedMaterial extends Material
	native
	DontSortProp
	noexport;

enum EBlendingMode
{
	Blending_Opaque,
	Blending_Alpha,
	Blending_Add,
	Blending_Modulated,
//	Blending_AlphaModulate_MightNotFogCorrectly,
	Blending_Darken,
	Blending_Brighten,
	Blending_Invert,
	Blending_Multiply,
	Blending_Ghost,
	Blending_PlainColor,
	Blending_Burn,
	Blending_Dodge,
	Blending_Silhouette
//	Blending_PlainAlpha,
//	Blending_Negative,
};
