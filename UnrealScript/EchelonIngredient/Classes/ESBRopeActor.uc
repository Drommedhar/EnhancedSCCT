class ESBRopeActor extends ESoftBodyActor native placeable;

#exec OBJ LOAD FILE=..\textures\Ingredients_Tex.utx 

var(SBRope) float		scaleU;
var(SBRope) float		lengthV;
var(SBRope) int			nbSeg;
var(SBRope) float		Length;
var(SBRope) float		Radius;
var(SBRope) int			nbSide;
var			int			prevNbSeg;
var			float		prevLength;
var			int			prevNbSide;

cpptext
{
	AESBRopeActor() {}
	virtual UPrimitive* ShouldBeTraceBy(AActor *SourceActor, DWORD TraceFlags,UBOOL &bProjHit);
	virtual void Build();
	virtual void PostEditChange();
}

defaultproperties
{
    scaleU=2.0000000
    lengthV=2.0000000
    nbSeg=10
    Length=10.0000000
    Radius=0.7500000
    nbSide=5
    prevNbSeg=10
    prevLength=10.0000000
    prevNbSide=5
    nbNormalizeIter=8
    pillsTest=true
    CollisionRadius=2.0000000
    Texture=SCX_basic_material'Ingredients_Tex.Object.Rope_BASIC'
}