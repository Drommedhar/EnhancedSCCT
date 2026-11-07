//=============================================================================
// EditorEngine: The UnrealEd subsystem.
// This is a built-in Unreal class and it shouldn't be modified.
//=============================================================================
class EditorEngine extends Engine
	native
	noexport
	transient;

#exec Texture Import File=Textures\Bad.pcx
#exec Texture Import File=Textures\BadHighlight.pcx
#exec Texture Import File=Textures\Bkgnd.pcx
#exec Texture Import File=Textures\BkgndHi.pcx
#exec Texture Import File=Textures\MaterialArrow.pcx MASKED=1
#exec Texture Import File=Textures\MaterialBackdrop.pcx

#exec NEW StaticMesh File="models\TexPropCube.Ase" Name="TexPropCube"
#exec NEW StaticMesh File="models\TexPropSphere.Ase" Name="TexPropSphere"

// Joshua - Fonts for UnrealEd
#exec Font IMPORT NAME=UnrealEdSmallFont FILE="..\Data\Textures\Font\UnrealEdSmallFont_Page0.bmp" FILE1="..\Data\Textures\Font\UnrealEdSmallFont_Page1.bmp" CHARACTERSPERPAGE=128 FIRSTCHAR=0 REMAP=0 MASKED=0 ALPHATEXTURE=1
#exec Font IMPORT NAME=UnrealEdMediumFont FILE="..\Data\Textures\Font\UnrealEdMediumFont_Page0.bmp" FILE1="..\Data\Textures\Font\UnrealEdMediumFont_Page1.bmp" CHARACTERSPERPAGE=128 FIRSTCHAR=0 REMAP=0 MASKED=0 ALPHATEXTURE=1
#exec Font IMPORT NAME=UnrealEdLargeFont FILE="..\Data\Textures\Font\UnrealEdLargeFont_Page0.bmp" FILE1="..\Data\Textures\Font\UnrealEdLargeFont_Page1.bmp" CHARACTERSPERPAGE=128 FIRSTCHAR=0 REMAP=0 MASKED=0 ALPHATEXTURE=1

// Objects.
var const int         NotifyVtbl;
var const level       Level;
var const model       TempModel;
var const texture     CurrentTexture;
var const staticmesh  CurrentStaticMesh;
var const mesh		  CurrentMesh;
var const class       CurrentClass;
var const transbuffer Trans;
var const textbuffer  Results;
var const int         Pad[8];

// Textures.
var const texture Bad, Bkgnd, BkgndHi, BadHighlight, MaterialArrow, MaterialBackdrop;

// Used in UnrealEd for showing materials
var staticmesh	TexPropCube;
var staticmesh	TexPropSphere;

// Toggles.
var const bool bFastRebuild, bBootstrapping;

// Other variables.
var const config int AutoSaveIndex;
var const int AutoSaveCount, Mode, TerrainEditBrush, ClickFlags;
var const float MovementSpeed;
var const package PackageContext;
var const vector AddLocation;
var const plane AddPlane;

// Misc.
var const array<Object> Tools;
var const class BrowseClass;

// Grid.
var const int ConstraintsVtbl;
var(Grid) config bool GridEnabled;
var(Grid) config bool DupOffsetEnabled;
var(Grid) config bool SnapVertices;
var(Grid) config float SnapDistance;
var(Grid) config vector GridSize;

// Rotation grid.
var(RotationGrid) config bool RotGridEnabled;
var(RotationGrid) config rotator RotGridSize;

// Advanced.
var(Advanced) config bool UseSizingBox;
var(Advanced) config bool UseAxisIndicator;
// ***********************************************************************************************
// * BEGIN UBI MODIF 
// * dchabot (23 nov. 2001)
// ***********************************************************************************************
var(Advanced) config bool UseTagDisplay;
var(Advanced) config bool ShowNavMarkers;
var bool WeGotOneSelectedSegment;
var actor m_currentActor;
var int PatrolIdxRelatedToSelectedEInfoPoint;
var ESoftBody currentSBColl;
var int GEOAddMode;
var string GEOMessage;
var bool hasSlide;
var bool hasNoSlide;
var bool hasHoist;
var bool hasNoHoist;
var bool hasGetOut;
var bool hasNoGetOut;
var bool hasEnabled;
var bool hasDisabled;
var byte SoundDevMode;
// ***********************************************************************************************
// * END UBI MODIF 
// * dchabot (23 nov. 2001)
// ***********************************************************************************************
var(Advanced) config float FovAngleDegrees;
var(Advanced) config bool GodMode;
var(Advanced) config bool AutoSave;
var(Advanced) config byte AutosaveTimeMinutes;
var(Advanced) config string GameCommandLine;
var(Advanced) config array<string> EditPackages;
var(Advanced) config bool AlwaysShowTerrain;
var(Advanced) config bool UseActorRotationGizmo;

defaultproperties
{
    Bad=Texture'Editor.Bad'
    Bkgnd=Texture'Editor.Bkgnd'
    BkgndHi=Texture'Editor.BkgndHi'
    BadHighlight=Texture'Editor.BadHighlight'
    MaterialArrow=Texture'Editor.MaterialArrow'
    MaterialBackdrop=Texture'Editor.MaterialBackdrop'
    TexPropCube=StaticMesh'Editor.TexPropCube'
    TexPropSphere=StaticMesh'Editor.TexPropSphere'
    GridSize=(X=16.0000000,Y=16.0000000,Z=16.0000000)
    ShowNavMarkers=true
    PatrolIdxRelatedToSelectedEInfoPoint=-1
}