class XBNK_Printer extends EGameplayObject;

defaultproperties
{
    bElectricObject=True
    bDestroyWhenDestructed=False
    DamagedMeshes(0)=(StaticMesh=StaticMesh'03_Bank_OBJ.Electronics.Lobby_PrinterB_BNK',CollPrimMesh=StaticMesh'03_Bank_OBJ.Electronics.Lobby_Printer_BNK_COL',Percent=0.000000)
    SpawnableObjects(0)=(SpawnAlwaysOn=False,SpawnClass=Class'EchelonEffect.XEM_ComputerTower',SpawnOnImpact=True,SpawnOffset=(X=0.000000,Y=0.000000,Z=0.000000),SpawnAtDamagePercent=0.000000,TriggerableActor=None,TriggerableParticleIdx=0)
    StopMalfuncSounds(0)=Sound'SCX_Dysfunction.Stop_random_Sfx_Dys_GenElec'
    PlayMalfuncSounds(0)=Sound'SCX_Dysfunction.Play_random_Sfx_Dys_GenElec'
    StaticMesh=StaticMesh'03_Bank_OBJ.Electronics.Lobby_Printer_BNK'
}
