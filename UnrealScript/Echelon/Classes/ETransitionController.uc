//=============================================================================
// ETransitionController
//
//      
//=============================================================================

class ETransitionController extends Object
	native;

// Transition
enum eCommandAction
{
	ecaNone,
	ecaWaitForEndCondition,		// No action, just wait for the end condition to occur( see the eCommandEndCondition enum )
	ecaPlayAnimation,			// Start an animation and wait for the end.
	ecaSetTweenTime,			// Set the tween time to use when starting the next animation in the EPawn.
								//   Used when exiting the transition system and comming back in the normal animation system.
	ecaTeleportCylinder,		// Teleport the cylinder to the specified position.
	ecaRotateCylinder,			// Rotate the cylinder to the specified direction.
	ecaStartOverlayAnim,		// Starts an overlay anim.
	ecaMaintainLookAt,			// Maintain a look at at a specified position.
	ecaNormalStop,				// Perform a normal run/walk stop( with speed decelaration, etc ).
	ecaSlideToPos,				// Slide the cylinder to the specified position.
	ecaCallback,				// Specifies a function to be called when executing the transition.
	ecaSynchronize,				// Synchronize the transition of 2 objects. One object transition execution is stopped until
								// the other object is at the synch point.
	ecaReserveCylinder,			// Reserve a cylinder in space. 
	ecaSetCollision				// Toggle the collision vs NPC on/off.
};

enum eCommandEndCondition
{
	eecNone,
	eecDelay,					// Wait for the specified number of seconds.
	eecWaitForEndAnim,			// Wait for the end of the current animation.
	eecWaitForAnimPos,			// Wait for a specific position in the current animation.
	eecWaitForLeftFoot,			// Wait until the left foot is on the floor.
	eecWaitForRightFoot,		// Wait until the right foot is on the floor.
	eecWaitForSpecifiedSpeed,	// Wait until the speed is as specified by the target speed of the state.
	eecCallback,				// Specify a function to call when testing if the command is done.
	eecSynchronize				// Synchronize the transition of 2 objects. One object transition execution is stopped until
								// the other object is at the synch point.
};

enum eCommandAnimType
{
	eatNone,
	eatTurnLeftWalk,
	eatTurnRightWalk,
	eatTurnLeftRun,
	eatTurnRightRun,
	eatWalkStopLeft,
	eatWalkStopRight,
	eatRunStopLeft,
	eatRunStopRight,
	eatFastLookAt,
	eatStartJogTweenPos,
	eatStartJog,
	eat180DegreeTurnToBack,
	eat180DegreeTurnToFront,
	eatTurnOnSpotLeft,
	eatTurnOnSpotRight,
	eatDroneStart,
	eatDroneStop,
	eatWalkStressedStopLeft,
	eatWalkStressedStopRight,
	eatSwitchPos,
	eatDefaultWait
};
//abhishek

enum eTestOrigin
{
	eMove,
	eStopMovement
};

enum eTransitionCategory
{
	etcStartWalk,
	etcStartRun,
	etc180Turn,
	etcTurnOnSpot,
	etcWalkStop,
	etcRunStop,
	etcSwitchPos,
	etcNUM_TRANSITION					// MUST BE LAST.
};


Struct native TransitionCommand
{
	var eCommandEndCondition			m_eEndCondition;
	var eCommandAction					m_eCommandAction;
	var eCommandAnimType				m_eAnimation;
	var int								m_iTransitionID;
	var bool							m_bActionDone;
	var bool							m_bBlockNormalMoveProcessing;
	var bool							m_bCommandDone;
	var bool							m_bContinueToExecuteCommands;
	var bool							m_bUsingRootMotion;
	var bool							m_bSetAnimStartFrame;
	var eTransitionCategory				m_eCurrentTransitionType;
	var int								m_pGoalID;
	var EPawn							m_pObject;

	var vector 							m_vVector1;		// Not used under that name. See the defines in UETransitionController.cpp.
	var	vector							m_vVector2;		// Not used under that name. See the defines in UETransitionController.cpp.
	var	vector							m_vVector3;		// Not used under that name. See the defines in UETransitionController.cpp.
	var int								m_iInt1;		// Not used under that name. See the defines in UETransitionController.cpp.
	var int								m_iInt2;		// Not used under that name. See the defines in UETransitionController.cpp.
	var int								m_iInt3;		// Not used under that name. See the defines in UETransitionController.cpp.
	var int								m_iInt4;		// Not used under that name. See the defines in UETransitionController.cpp.
	var int								m_iInt5;		// Not used under that name. See the defines in UETransitionController.cpp.
	var int								m_iInt6;		// Not used under that name. See the defines in UETransitionController.cpp.
	var int								m_iInt7;		// Not used under that name. See the defines in UETransitionController.cpp.
	var float							m_fFloat1;		// Not used under that name. See the defines in UETransitionController.cpp.
	var float							m_fFloat2;		// Not used under that name. See the defines in UETransitionController.cpp.
	var float							m_fFloat3;		// Not used under that name. See the defines in UETransitionController.cpp.
	var float							m_fFloat4;		// Not used under that name. See the defines in UETransitionController.cpp.
	var float							m_fFloat5;		// Not used under that name. See the defines in UETransitionController.cpp.
	var float							m_fFloat6;		// Not used under that name. See the defines in UETransitionController.cpp.
	var name							m_Name1;		// Not used under that name. See the defines in UETransitionController.cpp.
	var bool							m_bBool1;		// Not used under that name. See the defines in UETransitionController.cpp.
	var bool							m_bBool2;		// Not used under that name. See the defines in UETransitionController.cpp.
	var bool							m_bBool3;		// Not used under that name. See the defines in UETransitionController.cpp.
	var bool							m_bBool4;		// Not used under that name. See the defines in UETransitionController.cpp.
};

var vector						m_vOldDestination;
var eTestOrigin					m_eLastTestOrigin;
var Array<TransitionCommand>	m_CommandStack;
var bool						m_bSetPhysics;
var	bool						m_bInitialized;
var int							m_ePhysics;
var	EAIController				m_pOwner; 
var vector						m_vRootBonePosition;
var int							m_iTransitionID;
var	bool						m_bNoTransition;
var	bool						m_bChangedCurrentGoalToTransition;
var name						m_bOldGoalID;
var bool						m_bCurrentTransitionCanBeInterupted;
var int							m_iOldGoalPriority;
var eTransitionCategory			m_eLastTransitionType;
var int							m_iLastCommandEndTimeStamp;
var bool						m_bDelayUntilNextTestTransitions;
var bool						m_bCurrentlyPerformingTransition;
var bool						m_bCurrentlyHaveADummyCylinder;

cpptext
{
	private:
		// Others.
		void	TestWhichFootIsOnFloor( UBOOL& bLeftFoot, UBOOL& bRightFoot, AEPawn* EPawn, MoveFlags eCurrentMoveFlag );
		UBOOL	PlayAnimation( FTransitionCommand& sCurrentCommand, AEPawn* EPawn, const FVector& Direction, MoveFlags eCurrentMoveFlag );
		void	PlayFastLookAtAnim( FTransitionCommand& sCurrentCommand, AEPawn* EPawn, const FVector& Direction );
		void	MaintainLookAt( AEPawn* EPawn, const FVector& Direction );
		void	TeleportCylinder( AEPawn* EPawn, const FVector& vDirection, FVector& vOffset, FVector& vVelocity, MoveFlags eCurrentMoveFlag, UBOOL bNoTest, UBOOL bOffsetIsAPosition );
		void	RotateCylinder( FTransitionCommand& sCommand, AEPawn* EPawn );
		void	PerformCommandAction( FTransitionCommand& sCurrentCommand, AEPawn* EPawn, const FVector& vDirection, MoveFlags eCurrentMoveFlag);
		void	TestCommandEndCondition( FTransitionCommand& sCurrentCommand, AEPawn* EPawn, const FVector& vDirection, MoveFlags eCurrentMoveFlag );
		void	PerformCommandCleanup( FTransitionCommand& sCurrentCommand, AEPawn* EPawn, MoveFlags eCurrentMoveFlag );
		void	PerformNormalStop( FTransitionCommand& sCommand, AEPawn* EPawn, const FVector& vDirection );
		void	PerformSlideToCommand( FTransitionCommand& sCurrentCommand, AEPawn* EPawn );
		UBOOL	PlayStopAnimation( FTransitionCommand& sCurrentCommand, AEPawn* EPawn, const FVector& Direction );
		UBOOL	SynchWithObject( FTransitionCommand& sCurrentCommand, const FVector& vDirection, MoveFlags eCurrentMoveFlag );
		void	PerformSetCollisionCommand( FTransitionCommand& sCurrentCommand, AEPawn* EPawn );

	public:
		//Contrustor
		UETransitionController(){};
		UETransitionController(ULevel *L);
		// Commands.
		void	PushWaitCommand( eCommandAction eAction, eCommandEndCondition eEndCondition, FLOAT fTime, UBOOL bFinishCurrentCycle = false );
		void	PushEmptyCommand();
		void	PushSetTweenCommand( FLOAT fTween, eCommandEndCondition eEndCondition = eecNone );
		void	PushAnimationCommand( const FVector& StartDirection, eCommandAnimType eAnim, FLOAT fEndPosition = 1.0f, FLOAT fNextAnimStartFrame = 0.0f, FLOAT fTween = 0.15f, FLOAT fAnimRate = 1.0f );
		void	PushTeleportCommand( FVector& vOffset, FVector& vVelocity, UBOOL bNoTest = false, UBOOL bOffsetIsAPosition = false );
		void	PushOverlayAnimCommand( FName& AnimName, FLOAT fAnimGroundSpeed, FLOAT fStartRatio, FLOAT fTargetRatio, FLOAT fRatioSpeed, FLOAT fChannelZeroPos, UBOOL bStopAtTargetRatio = true );
		void	PushMaintainLookAtCommand( FLOAT fTime, UBOOL bBlockNormalProcessing = false );
		void	PushRotateCommand( FVector& vFinalDirection, FVector& vOriginalDirection, FLOAT fRotationTime = 0.0f );
		void	PushNormalStopCommand( FLOAT fAlphaAccel, FLOAT fTime, FVector vGoalPos, FLOAT fAnimStopDist, FLOAT fSmallStepAnimSpeed, UBOOL bResetAnimChannel=true );
		void	PushSlideToCommand( FVector vDest, FLOAT fTime );
		void	PushCallback( AEAIPawn* EPawn, TransitionCallback pActionCallback, UINT iActionValue1, UINT iActionValue2, TransitionCallback pEndConditionCallback, UINT iEndValue1, UINT iEndValue2 );
		void	PushSynchCommand( AEAIPawn* pOther, INT iID = 0 );
		void	PushReserveCylinderCommand( const FVector& vPosition, UBOOL bReserve );
		void	PushSetCollisionCommand( UBOOL bCollide, FLOAT fCollisionRadius, FLOAT fCollisionHeight );

		UBOOL	PerformTransitions( const FVector& Direction, MoveFlags eCurrentMoveFlag );
		UBOOL	TestForTransition( eTestOrigin eOrigin, const FVector& Destination, const FVector& Direction, MoveFlags eCurrentMoveFlag, const FVector& vDistToGoal, UBOOL bNeedToStopAtGoal, FLOAT fTargetMovementRatio, UBOOL bGoingFurniture = false );

		UBOOL	IsInTransition();
		void	ClearTransitions( AEPawn* EPawn );
		UBOOL	NeedToPauseBrain();
		void	IncrementTransitionCounter();
}

function DisplayDebug( Canvas Canvas, out float YL, out float YPos )
{
	local string T;
	local TransitionCommand Command;

	Canvas.SetDrawColor( 255, 255, 255 );

	T = "TransitionController( " $ m_CommandStack.Length $ "Commands ):";

	if( m_CommandStack.Length != 0 )
	{
		Command = m_CommandStack[0];
		T = T $ "Executing " @ GetEnum( enum'eCommandAction', Command.m_eCommandAction );
	}
	Canvas.DrawText( T, false );
    YPos += YL;
}
