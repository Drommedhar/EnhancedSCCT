//=============================================================================
// GameEngine: The game subsystem.
// This is a built-in Unreal class and it shouldn't be modified.
//=============================================================================
class GameEngine extends Engine
	native
	noexport
	transient;

// URL structure.
struct URL
{
	var string			Protocol,	// Protocol, i.e. "unreal" or "http".
						Host;		// Optional hostname, i.e. "204.157.115.40" or "unreal.epicgames.com", blank if local.
	var int				Port;		// Optional host port.
	var string			Map;		// Map name, i.e. "SkyCity", default is "Index".
	var array<string>	Op;			// Options.
	var string			Portal;		// Portal to enter through, default is "".
	var bool			Valid;
};

var Level			GLevel,
					GEntry;
var URL				LastURL;

var int GameStats; // for padding only

var bool			FramePresentPending;
var bool			m_bStopRenderWorld;
var bool			m_bRenderUpdateRequested;


var bool			m_bNetworkConnected;			// Network state
var bool			m_bGameStart;
var bool			m_bGameWasAlreadyPaused;
var bool			m_bEnginePause;
var float			m_fNetworkStatusCheckTime;		// Network state
var int				m_pProfileManager;
var int				m_iRandomTip;

var int			m_mapChanged;

