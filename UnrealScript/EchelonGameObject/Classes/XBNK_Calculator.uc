class XBNK_Calculator extends EGameplayObject;

defaultproperties
{
    bElectricObject=True
    HitPoints=200
    DamagedMeshes(0)=(StaticMesh=StaticMesh'03_Bank_OBJ.Electronics.Lobby_CalculatorB_BNK',CollPrimMesh=None,Percent=50.000000)
    SpawnableObjects(0)=(SpawnAlwaysOn=False,SpawnClass=Class'EchelonEffect.XEM_ComputerKeyboard',SpawnOnImpact=True,SpawnOffset=(X=0.000000,Y=0.000000,Z=0.000000),SpawnAtDamagePercent=0.000000,TriggerableActor=None,TriggerableParticleIdx=0)
    ShatterSound=Sound'SCx_DestroyableObject.Play_random_Sfx_Electronic_Dest'
    StaticMesh=StaticMesh'03_Bank_OBJ.Electronics.Lobby_Calculator_BNK'
    ColFlagNPCShot=ECF_Block
}
