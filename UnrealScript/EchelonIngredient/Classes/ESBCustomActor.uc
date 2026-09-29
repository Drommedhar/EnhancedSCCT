class ESBCustomActor extends ESoftBodyActor native placeable;

var(SBCustom)	bool UseSubDiv;
var				bool prevUseSubDiv;

cpptext
{
	AESBCustomActor() {}
	virtual UPrimitive* ShouldBeTraceBy(AActor *SourceActor, DWORD TraceFlags,UBOOL &bProjHit);
	virtual void Build();
	virtual void PostEditChange();
}

defaultproperties
{
    UseSubDiv=true
    prevUseSubDiv=true
    collRepulse=0.1000000
    nbIter=3
    nbNormalizeIter=2
    collSubDiv=1
    bIsCustom=true
    PlasticCollisionSnd=Sound'SCX_FisherFoleyFinal.Play_random_Fol_SoftBodyPlastic'
    ClothCollisionSnd=Sound'SCX_FisherFoleyFinal.Play_random_Fol_SoftBodyClothe'
}