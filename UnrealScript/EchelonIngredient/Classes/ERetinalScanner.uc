class ERetinalScanner extends EDoorOpener
	native;

#exec OBJ LOAD FILE=..\Sounds\SCX_Barks_RetinalScanner.uax
#exec OBJ LOAD FILE=..\Sounds\SCX_RetinalScanner.uax
var enum ECHELON_RETINAL_SCAN_STATUS
{
    ERSS_WAITING,
    ERSS_SCANNING,
    ERSS_PROCESSING,
    ERSS_GRANTING,
    ERSS_DENYING
} eRetinalScanStatus;

var(Access) class<EPawn>	RequiredClass;
var(Access) class<EPawn>	GrantedClass;
var(Access) array<EPawn>	GrantedPawns;

var	EPawn				User;
var EPlayerController   oPC;
var EchelonLevelInfo	eLevel;
var	EchelonGameInfo		eGame;
//var EMainHUD			my_hud;
var bool				bWasAGrabbedScan;
var bool				GrantedByRequiredPawn;

function PostBeginPlay()
{
    Super.PostBeginPlay();

    eLevel = EchelonLevelInfo(Level);
	eGame  = EchelonGameInfo(Level.Game);
}

event ValidateUser( Pawn Scanned )
{
	User = EPawn(Scanned);

	if( User == None )
    {
		Log("Problem with ValidateUser type");
    }
    
	GotoState(,'Validate');
}
function EPlayerController TakeClosestPlayer()
{
	local int i;
	local float closestDistance;
	local EPlayerController EPC;

	closestDistance = 1000;
	EPC = None;

	for(i=0; i<Level.Game.pPlayerList.Length; i++)
	{
		if( Level.Game.pPlayerList[i].GetStateName() == 's_Grab' || Level.Game.pPlayerList[i].GetStateName() == 's_coopSyncAction')
		{
			if(VSize(Level.Game.pPlayerList[i].Pawn.Location - User.Location) < closestDistance)
			{
				EPC = EPlayerController(Level.Game.pPlayerList[i]);
				closestDistance = VSize(oPC.ePawn.Location - User.Location);
			}
		}
	}

	return EPC;
}

event ValidateCoopUser(Pawn Scanned, bool primary)
{

	User = EPawn(Scanned);

	if( User == None )
    {
		Log("Problem with ValidateUser type");
    }
    
	if(!User.Controller.bIsPlayer)  	// take closest EPC in grab state (grabbing this NPC)
	{
		oPC = EAIController(User.Controller).LinkedPlayer;
		log("EPC grabbing the EAIPawn :" $oPC);
	}
	else
		oPC = EPlayerController(User.Controller);	// use is an EPC

	if( oPC == None )
		Log("ERROR: Level PlayerController shouldn't be None");

	if(User.Controller.GetStateName() == 's_Grabbed')
    {
        bWasAGrabbedScan = true;
    }
    else
    {
        bWasAGrabbedScan = false;
    }

	if(primary)
		GotoState(,'Exit');
	else
		GotoState(,'Validate');
}

event bool IsGranted( EPawn pawn, bool skipObjectState)
{
	local int i;

	// check required class
	if(Level.bMultiplayerMap)
	{
		log("RequiredClass: "$RequiredClass.name$" ;"$pawn.IsA(RequiredClass.name)); 
		if(RequiredClass != None && pawn.IsA(RequiredClass.name))
		{
			GrantedByRequiredPawn = true;
			if(!skipObjectState)
				ObjectState = EObjectState_default;
			return true;
		}
		else
			GrantedByRequiredPawn = false;
	}	
	// check class
	if( GrantedClass != None && pawn.IsA(GrantedClass.name)) 
	{
		if(!skipObjectState)
			ObjectState = EObjectState_default;
		return true;
	}

	// check pawns
	for( i=0; i<GrantedPawns.Length; i++ )
	{
		if( GrantedPawns[i] == pawn )
		{
			if(!skipObjectState)
				ObjectState = EObjectState_default;
			return true;
		}
	}

	return false;
}

// When scanner is not used
auto state s_Idle
{
}

// Scanner is being used by Sam
state s_Use
{
Validate:
    eRetinalScanStatus = ERSS_WAITING;

	if(!User.Controller.bIsPlayer)  	// take closest EPC in grab state
	{
		oPC = EAIController(User.Controller).LinkedPlayer;
		log("EPC grabbing the EAIPawn :" $oPC);
	}
	else
		oPC = EPlayerController(User.Controller);	// use is an EPC

	if( oPC == None )
		Log("ERROR: Level PlayerController shouldn't be None");

	PlaySound( Sound'SCX_Barks_RetinalScanner.Play_Random_SPC_Ret_Sca_Pro', SLOT_SFX );
	PlaySound( Sound'SCX_RetinalScanner.Play_Sfx_RetinalScan', SLOT_SFX );

    if(User.Controller.GetStateName() == 's_Grabbed')
    {
        bWasAGrabbedScan = true;
    }
    else
    {
        bWasAGrabbedScan = false;
    }

    eRetinalScanStatus = ERSS_SCANNING;
    Sleep(3);
    eRetinalScanStatus = ERSS_PROCESSING;

	// Abort in case NPC was interrupted
	if( User == None || User.Controller == None )
		Stop;

    if( IsGranted(User, false) )
	{
		// Send 
		if( User.Controller.GetStateName() == 's_Grabbed' )
			TriggerLinkedActors(oPC.pawn);
		else
			TriggerLinkedActors(User);

        eRetinalScanStatus = ERSS_GRANTING;

		PlaySound( Sound'SCX_Barks_RetinalScanner.Play_Random_SPC_Ret_Sca_Pos', SLOT_SFX );
		PlaySound( Sound'SCX_RetinalScanner.Play_Sfx_RetinalScanOk', SLOT_SFX );
	}
	else
	{
        eRetinalScanStatus = ERSS_DENYING;

		// Inform alarm that access was denied
		if( AIZone != None )
			AIZone.StartAlarm(User.Controller.Pawn,self.Location,false,oPC.EPawn);

		PlaySound( Sound'SCX_Barks_RetinalScanner.Play_Random_SPC_Ret_Sca_Neg', SLOT_SFX );
		PlaySound( Sound'SCX_RetinalScanner.Play_Sfx_RetinalScanNok', SLOT_SFX );
	}

    Sleep(2);

	// Abort in case NPC was interrupted
	if( User == None || User.Controller == None )
		Stop;

    // Restore View if set above
    if( User.Controller.bIsPlayer || bWasAGrabbedScan )
	{
		//EMainHUD(oPC.myHud).NormalView();
		oPC.AnimEnd(79);
		Interaction.PostInteract(oPC);
	}
	else
		Interaction.PostInteract(User.Controller);

    eRetinalScanStatus = ERSS_WAITING;
}

// multiplayer state;
state s_UseCoop
{
Validate:
    eRetinalScanStatus = ERSS_WAITING;

	PlaySound( Sound'SCX_Barks_RetinalScanner.Play_Random_SPC_Ret_Sca_Pro', SLOT_SFX );

    eRetinalScanStatus = ERSS_SCANNING;
    //Sleep(3);
    eRetinalScanStatus = ERSS_PROCESSING;

	//Sleep(3);
	if( IsGranted(User, true) )
	{
		// Send 
		if( User.Controller.GetStateName() == 's_Grabbed' )
			TriggerLinkedActors(oPC.pawn);
		else
			TriggerLinkedActors(User);

        eRetinalScanStatus = ERSS_GRANTING;

		PlaySound( Sound'SCX_Barks_RetinalScanner.Play_Random_SPC_Ret_Sca_Pos', SLOT_SFX );
	}
	else
	{
        eRetinalScanStatus = ERSS_DENYING;

		// Inform alarm that access was denied
		if( AIZone != None)
			AIZone.StartAlarm(User.Controller.Pawn,self.Location);

		PlaySound( Sound'SCX_Barks_RetinalScanner.Play_Random_SPC_Ret_Sca_Neg', SLOT_SFX );
	}

    Sleep(2);

Exit:
	IsGranted(User, true);	// upadte dependencies

    // Restore View if set above
    if( User.Controller.bIsPlayer || bWasAGrabbedScan )
	{
		Interaction.PostInteract(oPC);
	}
	else
		Interaction.PostInteract(User.Controller);

    eRetinalScanStatus = ERSS_WAITING;
}

event SetDefaults()
{
	if(StaticMesh == None || StaticMesh.Name == 'g_o')
		SetStaticMesh(StaticMesh(DynamicLoadObject("Ingredients_obj.retinal_scanner.SCX_Retinal_Scanner", class'StaticMesh')));
}

cpptext
{
	virtual void Hacked( const eGOMsgEvent &event, AEPlayerController *hacker );
	virtual void DoorClosed();
}

defaultproperties
{
    eEEVAction=eEEVActions_DistanceHack
    eHackingLevel=HDIFF_3
    bEEVActive=True
    bElectricObject=True
    bIgnoreOCP=False
    ObjectState=EObjectState_off
    CollisionRadius=15.000000
    CollisionHeight=20.000000
    ColFlagPlayer=ECF_Block
    ColFlagNPC=ECF_Block
    InteractionClass=Class'EchelonIngredient.ERetinalScannerInteraction'
}
