class ESBPatchActor extends ESoftBodyActor native placeable;

var(SBPatch) float		scaleU;
var(SBPatch) float		scaleV;
var(SBPatch) int		nbU;
var(SBPatch) int		nbV;
var(SBPatch) float		Ulength;
var(SBPatch) float		Vlength;
var(SBPatch) bool		TopLeftFixed;
var(SBPatch) bool		TopRightFixed;
var(SBPatch) bool		BottomLeftFixed;
var(SBPatch) bool		BottomRightFixed;
var(SBPatch) bool		TopFixed;
var(SBPatch) bool		BottomFixed;
var(SBPatch) bool		LeftFixed;
var(SBPatch) bool		RightFixed;
var			 bool		prevTopLeftFixed;
var			 bool		prevTopRightFixed;
var			 bool		prevBottomLeftFixed;
var			 bool		prevBottomRightFixed;
var			 bool		prevTopFixed;
var			 bool		prevBottomFixed;
var			 bool		prevLeftFixed;
var			 bool		prevRightFixed;
var			 int			prevNbU;
var			 int			prevNbV;
var			 float		prevUlength;
var			 float		prevVlength;

cpptext
{
	AESBPatchActor() {}
	virtual UPrimitive* ShouldBeTraceBy(AActor *SourceActor, DWORD TraceFlags,UBOOL &bProjHit);
	virtual void Build();
	virtual void PostEditChange();
}

defaultproperties
{
    scaleU=1.0000000
    scaleV=1.0000000
    nbU=3
    nbV=3
    Ulength=10.0000000
    Vlength=10.0000000
    TopFixed=True
    prevNbU=3
    prevNbV=3
    prevUlength=10.0000000
    prevVlength=10.0000000
    collRepulse=0.1000000
    nbIter=3
    nbNormalizeIter=2
    collSubDiv=1
    PlasticCollisionSnd=Sound'SCX_FisherFoleyFinal.Play_random_Fol_SoftBodyPlastic'
    ClothCollisionSnd=Sound'SCX_FisherFoleyFinal.Play_random_Fol_SoftBodyClothe'
}