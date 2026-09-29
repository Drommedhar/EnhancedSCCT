class XBNK_Thermostat_BNK extends EGameplayObject;

defaultproperties
{
    bElectricObject=True
    bDamageable=False
    SpawnableObjects(0)=(SpawnAlwaysOn=False,SpawnClass=Class'EchelonEffect.XEM_ComputerKeyboard',SpawnOnImpact=True,SpawnOffset=(X=0.000000,Y=0.000000,Z=0.000000),SpawnAtDamagePercent=0.000000,TriggerableActor=None,TriggerableParticleIdx=0)
    ShatterSound=Sound'SCx_DestroyableObject.Play_random_Sfx_Electronic_Dest'
    StaticMesh=StaticMesh'03_Bank_OBJ.Electronics.Vault_Thermostat_BNK'
    CollisionRadius=60.000000
    ColFlagPlayer=ECF_Detect
    ColFlagHavok=ECF_Detect
}
