class EHandCuffs extends EGameplayObject
	native;

var()(LockPick) stPickLockInfo	PickLockSetting;

event SetDefaults()
{
    Super.SetDefaults();
	if(Mesh == None || Mesh.Name == 'g_o')
		SetMesh(Mesh(DynamicLoadObject("Ingredients_skel.HandCuffs", class'SkeletalMesh')));
}

defaultproperties
{
    PickLockSetting=(Combinaison[0]=PL_UpLeft,Combinaison[1]=PL_UpLeft,Combinaison[2]=PL_UpLeft,Combinaison[3]=PL_UpLeft,Combinaison[4]=PL_UpLeft,Combinaison[5]=PL_UpLeft,TimePerQuadrant=1.000000,TiltPerQuadrant=2,MoveThreshold=0.300000)
    bHidden=True
    bUseCollision=False
    DrawType=DT_Mesh
    InteractionClass=Class'EchelonIngredient.EHandCuffsInteraction'
}
