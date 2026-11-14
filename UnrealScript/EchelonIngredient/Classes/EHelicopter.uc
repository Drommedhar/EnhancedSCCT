class EHelicopter extends EGameplayObject
	native;

var()	sPartInfo	MainRotor,
					MainRotorBlured,
					TailRotor,
					TailRotorBlured;
var() bool			ShowSmoothMovement;

var() editconst ELight			lgtSpot;
var() editconst EGameplayObject	goMainRotor,
								goMainRotorBlured,
								goTailRotor,
								goTailRotorBlured;

event SetDefaults()
{
	if (StaticMesh == None || StaticMesh.Name == 'g_o')
		SetStaticMesh(StaticMesh(DynamicLoadObject("04_Penthouse_Memorable_OBJ.vehicule.Helicoptere_Frame", class'StaticMesh')));

	if (MainRotor.PartMesh == None)
	{
		MainRotor.PartMesh = StaticMesh(DynamicLoadObject("04_Penthouse_Memorable_OBJ.vehicule.Helicoptere_Palme", class'StaticMesh'));
		MainRotor.PartTranslation = vect(0, 0, 130.0);
		MainRotor.PartRotation.Yaw = 100000;
	}

	if (TailRotor.PartMesh == None)
	{
		TailRotor.PartMesh = StaticMesh(DynamicLoadObject("04_Penthouse_Memorable_OBJ.vehicule.Helicoptere_Palme_03", class'StaticMesh'));
		TailRotor.PartTranslation = vect(-517.0, -42.0, 37);
		TailRotor.PartRotation.Pitch = 150000;
	}

	if (TailRotorBlured.PartMesh == None)
	{
		TailRotorBlured.PartMesh = StaticMesh(DynamicLoadObject("04_Penthouse_Memorable_OBJ.vehicule.Helicoptere_Palme_04", class'StaticMesh'));
		TailRotorBlured.PartTranslation = vect(-517.0, -42.0, 37);
		TailRotorBlured.PartRotation.Pitch = 50000;
	}

	if (MainRotorBlured.PartMesh == None)
	{
		MainRotorBlured.PartMesh = StaticMesh(DynamicLoadObject("04_Penthouse_Memorable_OBJ.vehicule.Helicoptere_Palme_02", class'StaticMesh'));
		MainRotorBlured.PartTranslation = vect(0, 0, 130.0);
		MainRotorBlured.PartRotation.Yaw = 25000;
	}

}


cpptext
{
	virtual void PostScriptDestroyed();
	virtual UBOOL Tick( FLOAT DeltaTime, enum ELevelTick TickType );
	void RefreshAllParts();
	void UpdatePart( AEGameplayObject **part, const FsPartInfo &info );
    UBOOL CollectStaticMeshes(TArray<UStaticMesh*> &, const FZoneBits *_zonebits);
}

defaultproperties
{
    bDamageable=False
    CollisionRadius=250.0000000
    CollisionHeight=125.0000000
}