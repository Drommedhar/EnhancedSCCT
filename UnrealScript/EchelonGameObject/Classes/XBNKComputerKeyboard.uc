class XBNKComputerKeyboard extends EComputerKbrd;

event SetDefaults()
{
	if (StaticMesh == None || StaticMesh.Name == 'g_o')
		SetStaticMesh(StaticMesh(DynamicLoadObject("03_Bank_OBJ.Electronics.Computer_KeyBoard_BNK", class'StaticMesh')));
}

defaultproperties
{
    HitPoints=300
    SpawnableObjects(0)=(SpawnAlwaysOn=False,SpawnClass=Class'EchelonEffect.XEM_ComputerKeyboard',SpawnOnImpact=True,SpawnOffset=(X=0.000000,Y=0.000000,Z=0.000000),SpawnAtDamagePercent=0.000000,TriggerableActor=None,TriggerableParticleIdx=0)
    Begin Object Class=ActionComponent Name=ActionComponent13
        Anim="KbrdStNmFd2"
        OffsetLoc=(X=59.000000,Y=0.000000,Z=0.000000)
        Rot=(X=-1.000000,Y=0.000000,Z=0.000000)
    End Object
    ActionComponent=ActionComponent'EchelonGameObject.ActionComponent13'
}
