class EExtinguisher extends EGameplayObject;

event SetDefaults()
{
	if (StaticMesh == None || StaticMesh.Name == 'g_o')
		SetStaticMesh(StaticMesh(DynamicLoadObject("Ingredients_obj.Extinguishers.Extinguisher", class'StaticMesh')));
	if (CollisionPrimitive == None || CollisionPrimitive.Name == 'g_o')
		SetCollisionPrim(StaticMesh(DynamicLoadObject("Ingredients_obj.Extinguishers.Extinguisher", class'StaticMesh')));
}

defaultproperties
{
    bShatterable=True
    bDestroyWhenDestructed=False
    SpawnableObjects(0)=(SpawnAlwaysOn=False,SpawnClass=Class'EchelonIngredient.EExtinguisherEmitter',SpawnOnImpact=True,SpawnOffset=(X=0.000000,Y=0.000000,Z=0.000000),SpawnAtDamagePercent=100.000000,TriggerableActor=None,TriggerableParticleIdx=0)
    CollisionRadius=12.000000
    CollisionHeight=34.000000
    ColFlagPlayer=ECF_Block
    ColFlagNPC=ECF_Detect
    ColFlagProj=ECF_BlockCP
    ColFlagNPCShot=ECF_BlockCP
}
