class EFileCabinet extends EGameplayObject;

enum eFileCabState
{
	FILECAB_None,
	FILECAB_Opening,
	FILECAB_Closing,
};

var EGameplayObject Drawer;
var vector			OpenOffset;
var vector			OpenSpeed;

function PostBeginPlay()
{
	Super.PostBeginPlay();

	drawer = spawn(class'EGameplayObject', self);
	drawer.SetBase(self);
	drawer.SetStaticMesh(StaticMesh'Ingredients_obj.FileCabinet.SCX_FileCabinet_Files');
	drawer.bDamageable = false;
}

state s_CabinetState
{
Move:
	Enable('Tick');
}

auto state s_Closed extends s_CabinetState
{
	function Trigger( actor Other, pawn EventInstigator, optional name EventID )
	{
		if( Other == Interaction )
			GotoState('s_Opened', 'Move');
		else
			Super.Trigger(Other, EventInstigator, EventID);
	}
	function Tick( float deltaTime )
	{
		local vector newRelLocation;
		Super.Tick(deltaTime);

		newRelLocation = drawer.RelativeLocation;
		newRelLocation -= deltaTime * OpenSpeed;
		if( newRelLocation.X <= 0 )
		{
			newRelLocation = vect(0,0,0);
			Disable('Tick');
		}
		drawer.SetRelativeLocation(newRelLocation);
	}
}

state s_Opened extends s_CabinetState
{
	function Trigger( actor Other, pawn EventInstigator, optional name EventID )
	{
		if( Other == Interaction )
			GotoState('s_Closed', 'Move');
		else
			Super.Trigger(Other, EventInstigator, EventID);
	}
	function Tick( float deltaTime )
	{
		local vector newRelLocation;
		Super.Tick(deltaTime);

		newRelLocation = drawer.RelativeLocation;
		newRelLocation += deltaTime * OpenSpeed;
		if( newRelLocation.X >= OpenOffset.X )
		{
			newRelLocation = OpenOffset;
			Disable('Tick');
			SendPattern(GOEV_Trigger, None);
		}
		drawer.SetRelativeLocation(newRelLocation);
	}
}

defaultproperties
{
    OpenOffset=(X=50.000000,Y=0.000000,Z=0.000000)
    OpenSpeed=(X=110.000000,Y=0.000000,Z=0.000000)
    bDamageable=False
    StaticMesh=StaticMesh'Ingredients_obj.FileCabinet.SCX_FileCabinet'
    CollisionRadius=65.000000
    ColFlagPlayer=ECF_Block
    InteractionClass=Class'EchelonIngredient.ESearchFileInteraction'
}
