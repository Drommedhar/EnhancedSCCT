class XBNK_Garden_Projector02 extends EGameplayObjectLight;

defaultproperties
{
    bDamageable=False
    bShatterable=False
    ShatterSound=Sound'SCx_DestroyableObject.Play_random_Sfx_Med_Light_Dest'
    StaticMesh=StaticMesh'03_Bank_OBJ.Lights.Garden_Projector02_BNK'
    CollisionPrimitive=StaticMesh'03_Bank_OBJ.Lights.Garden_Projector02_BNK_COL'
    ColFlagPlayer=ECF_BlockCP
    ColFlagHavok=ECF_BlockCP
    ColFlagNPC=ECF_BlockCP
    ColFlagProj=ECF_BlockCP
    ColFlagNPCShot=ECF_BlockCP
    ColFlagNPCVision=ECF_BlockCP
    HeatIntensity=0.500000
}
