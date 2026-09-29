class XBNK_Fax extends EGameplayObject;

defaultproperties
{
    bElectricObject=True
    bDestroyWhenDestructed=False
    DamagedMeshes(0)=(StaticMesh=StaticMesh'03_Bank_OBJ.Electronics.Lobby_FaxB_BNK',CollPrimMesh=StaticMesh'03_Bank_OBJ.Electronics.Lobby_Fax_BNK_COL',Percent=0.000000)
    SpawnableObjects(0)=(SpawnAlwaysOn=False,SpawnClass=Class'EchelonEffect.XEM_ComputerTower',SpawnOnImpact=True,SpawnOffset=(X=0.000000,Y=0.000000,Z=0.000000),SpawnAtDamagePercent=0.000000,TriggerableActor=None,TriggerableParticleIdx=0)
    ShatterSound=Sound'SCx_DestroyableObject.Play_random_Sfx_Phone_Dest'
    StopMalfuncSounds(0)=Sound'SCX_Dysfunction.Stop_random_Sfx_Dys_GenElec'
    PlayMalfuncSounds(0)=Sound'SCX_Dysfunction.Play_random_Sfx_Dys_GenElec'
    MalfunctionMaskingIntensity=SM_MediumMasking
    StaticMesh=StaticMesh'03_Bank_OBJ.Electronics.Lobby_Fax_BNK'
    CollisionHeight=8.000000
    CollisionPrimitive=StaticMesh'03_Bank_OBJ.Electronics.Lobby_Fax_BNK_COL'
    ColFlagPlayer=ECF_BlockCP
    ColFlagNPC=ECF_BlockCP
    ColFlagProj=ECF_BlockCP
    ColFlagNPCShot=ECF_BlockCP
    ColFlagNPCVision=ECF_BlockCP
}
