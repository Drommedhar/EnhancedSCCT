class EDynamicLight extends ELight
	notplaceable
	native;

defaultproperties
{
    SpotTexture=Texture'Renderer_Tex.Spot.spot_bw'
    bEnableSpecular=False
    LightEffect=LE_EPP_Omni
    bDynamicLight=True
    bNoDelete=False
}
