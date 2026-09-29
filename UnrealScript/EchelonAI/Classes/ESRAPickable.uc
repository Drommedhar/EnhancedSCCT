class ESRAPickable extends ESRA
	native
	placeable;

const PICK_ANIM_OFFSET_X = 38.307f;
const PICK_ANIM_OFFSET_Y = -32.719f;

const DROP_ANIM_OFFSET_X = 1.354f;
const DROP_ANIM_OFFSET_Y = -44.457f;

var EGameplayObject			SRAGO;
var() class<EGameplayObject>	SRAGOClass;

cpptext
{
public:
	virtual UBOOL	GetFocus( const AActor** poFocus,
							  const UBOOL bSecondPart) const;
	virtual	UBOOL	IsAvailable(AEAIController* poController) const;
	virtual UBOOL	GetAttachee(AActor** poAttachee);

private:
	virtual UBOOL	GetActionLocation(const AEAIController* poUser, 
									  FVector* pvecLoc,
									  const UBOOL bSecondLocation) const;
	
}

//-------------------------------------[Matthew Clarke - 15 Mar 2004]-----
// Function : PostBeginPlay
// 
// Description : -
//------------------------------------------------------------------------
function PostBeginPlay()
{
	Super.PostBeginPlay();

	SRAGO = Spawn(SRAGOClass, self, , ToWorld(Vect(0.0f, 0.0f, 5.0f)));
    SRAGO.bPickable = true;
}

event SetDefaults()
{
	if(StaticMesh == None)
		SetStaticMesh(StaticMesh(DynamicLoadObject("E3_Hokkaido_OBJ.SRA.TrashCan_01", class'StaticMesh')));
}

defaultproperties
{
    SRAGOClass=Class'EchelonAI.EPaperBall'
    SRAPatternClass=Class'EchelonAI.ESRAPickablePattern'
    MoveTo_RelativeLocation=(X=100.000000,Y=0.000000,Z=0.000000)
    Anim_AnimName="PickStNmPk2"
    AnimB_AnimName="PickStNmPl2"
    MoveToB_AnimName="PickStNmWk2"
    Attach_MemberIndex=1
    Attach_BoneName="CellBone"
    DrawType=DT_StaticMesh
}
