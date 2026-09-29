class SCX_canvas_material extends RenderedMaterial
	editinlinenew
	native;

enum EMaskMode
{
	eMaskMode_None,
	eMaskMode_Use,
	eMaskMode_Set,
};

enum EColorOP
{
	eColorOP_Modulate,
	eColorOP_Modulate2X,
	eColorOP_Modulate4X,
};

var Texture Base;
var Matrix m_transformPos;
var EBlendingMode BlendingMode;
var bool	ZTest;
var bool	ZWrite;
var bool	AlphaTest;
var BYTE	AlphaRef;

var EColorOP m_eColorOp;
var EMaskMode m_eMaksMode;

defaultproperties
{
    ZTest=true
    ZWrite=true
}