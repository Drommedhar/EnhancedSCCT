class E3DMapSystem extends Actor
	hideCategories(Advanced, Ai, CollFlag, Collision, Display, DL, EchelonHeat, Events, Havok, Interaction, Movement, Object, Sound, Surface, Wind)
	placeable
	native;

enum e3DMapStructure
{
	e3DStruct_Floor,
	e3DStruct_Wall,
};

enum e3DMapApplyShader
{
	e3DApply_None,
	e3DApply_Wall,
	e3DApply_Floor,
	e3DApply_Both,
};

enum e3DMapToggle
{
	e3DToggle_All,										// All rooms are visible
	e3DToggle_Adjacent,									// Selected & adjacents are visible
	e3DToggle_Selected,									// Selected only is visible
};

struct native st3DMapBeacon
{
	var() string					BeaconID;
	var() array<E3DBeacon>			Beacons;
};

struct native st3DMapObjective
{
	var() string					ObjID;
	var() array<st3DMapBeacon>		Beacons;
	var	  bool						bCompleted;
};

struct native st3DMapBlackBox
{
	var() string					BBName;
	var() StaticMeshActor			BBRoom;				// Main Root
	var() array<StaticMeshActor>	BBAdjacentRooms;	// Adjacent rooms
	var() E3DCameraTarget			BBCameraTarget;		// Camera information
	var   EAIZone					BBAIZone;
	var() array<EAIZone>			BBAIZones;
	var() array<EZoneInfo>			BBZoneInfos;
	var	  vector					TargetPos;			// From cameraTarget or Bounding Box
	var	  array<int>				AdjacentRoomsIdx;	// Optimization
	var() bool						bHiddenArea;		// For box that will eventually become visible
	var	  bool						bVisited;			// Player has been into this zone
	var	  bool						bCurrent;			// Player currently in this zone
};

var()	array<st3DMapBlackBox>	MapBBs;
var()	array<st3DMapObjective>	MapObjectives;
var()	array<StaticMeshActor>	MapPath;
var		array<int>				MapPathIdx;

// Shaders
var(Shaders) Material			Shader_DefaultWall,
								Shader_DefaultFloor,
								Shader_Player,
								Shader_Selected,
								Shader_SelectedPlayer;
var(Shaders) e3DMapApplyShader  ePlayer,
								eSelected;

// Zoom
var(Cam)float					fMinZoom, fMaxZoom,
								fZoomSpeed;
var		float					fZoom;
var(Cam)int						iMinPitch, iMaxPitch,
								iMinYaw, iMaxYaw;
var(Cam)float					fRotSpeed;
var		vector					CamPosition;

// Internal
var 	bool					bActive;				// Menu is in use or not
var		e3DMapToggle			e3DToggle;				// All hidden modes
var		EPlayerController		currentEpc;				// Player using the menu
var		int						iSelected;				// Current selected BB
var		int						iSelectedIdx;			// Current bb in map path

cpptext
{
	virtual void PostBeginPlay();
	virtual void PostEditMove();
	virtual void PostPropEditChange(FName ChangedProp);
	virtual void PostLoad();
	virtual void CheckForErrors();
#ifndef RETAIL
	virtual void RenderDebug(FLevelSceneNode* SceneNode, FRenderInterface* RI);
#endif
	virtual UBOOL Tick( FLOAT DeltaTime, enum ELevelTick TickType );
	void RefreshBBs();
	void InitSystem();
	void UpdateSystem();
	UBOOL IsUsingAlarms() const;
	UBOOL IsAdjacent( const TArray<INT> &Adjacents, INT a ) const;
	UBOOL IsAlarmed( const INT &a ) const;
	INT GetCurrent() const;
	INT GetCurrentIdx() const;
	void UpdateBools( UBOOL &bAllowChangingFloor, UBOOL &bAllowChangingWall, const BYTE &eApplyShader ) const;
	UBOOL ApplyShader( const Fst3DMapBlackBox *bb, const BYTE &eApplyShader, UMaterial *material, const UBOOL &bAllowChangingFloor=true, const UBOOL &bAllowChangingWall=true );
	void Show( AEPlayerController *epc, const UBOOL &bShow );
	void NotifyVisitedZone( AEZoneInfo *zone );
	void NotifyToggleZone( const FString &id, const UBOOL &bShow );
	void NotifyToggleObj( const FString &id, const UBOOL &bShow );
	void NotifyToggleBeacon( const FString &id, const UBOOL &bShow );
	void NotifyMovedBeacon( const FString &id, const INT &newPos );
	void CycleBB( const UBOOL &bNext );
	void ToggleHidden();
	void Set3DMapToggle( const e3DMapToggle in_e3DMapToggle );
}

defaultproperties
{
    Shader_DefaultWall=SCX_unlit_material'Opsatmap_TEX.Opsatmap_All.TransparentGreen'
    Shader_DefaultFloor=SCX_glow_material'Opsatmap_TEX.Opsatmap_All.SolidGreen'
    Shader_Player=SCX_glow_material'Opsatmap_TEX.Opsatmap_All.FlashyGreen'
    Shader_Selected=SCX_glow_material'Opsatmap_TEX.Opsatmap_All.SolidWhite'
    Shader_SelectedPlayer=SCX_glow_material'Opsatmap_TEX.Opsatmap_All.FlashyWhite'
    ePlayer=e3DApply_Floor
    eSelected=e3DApply_Floor
    fMinZoom=50.000000
    fMaxZoom=300.000000
    fZoomSpeed=500.000000
    iMinPitch=-12000
    iMaxPitch=-1000
    fRotSpeed=50000.000000
    bHidden=True
    bIgnoreStasis=True
}
