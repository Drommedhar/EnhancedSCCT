class CubemapSampleInfo extends Info
	editinlinenew
	native
	placeable;

#exec Texture Import File=Textures\cubemap_info.pcx Name=S_CubemapInfo Mips=Off MASKED=1 NOCONSOLE

var(CubemapInfo) editinlineuse Cubemap CubemapTex;
var(CubemapInfo) bool UseOriginalFaceTexFormat;
var(CubemapInfo) bool SkipFromCubemapRebuild;
var int CubemapSize;
var(CubemapInfo) array<name> ExclusiveObjectsList;

defaultproperties
{
    UseOriginalFaceTexFormat=true
    CubemapSize=64
    Texture=Texture'Engine.S_CubemapInfo'
}