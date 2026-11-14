class EBomb extends EGameplayObject;

var() float	DefuseTime;				// Defusal looping animation time

event SetDefaults()
{
	if (StaticMesh == None || StaticMesh.Name == 'g_o')
		SetStaticMesh(StaticMesh(DynamicLoadObject("Ingredients_Obj.AlarmLight.SCX_AlarmLight", class'StaticMesh')));
}

defaultproperties
{
    DefuseTime=5.0000000
    Begin Object Class=ExplosionComponent Name=ExplosionComponent15
        explosionClass=Class'EchelonEffect.XExplosionC4'
    End Object
    ExplosionComponent=ExplosionComponent'EchelonIngredient.ExplosionComponent15'
    InteractionClass=Class'EchelonIngredient.EBombInteraction'
}