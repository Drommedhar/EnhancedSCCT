class XBNK_SmallComputer extends ELaptop;

defaultproperties
{
    ScreenSaver=SCX_glow_material'03_Bank_Tex.Electronics.PC_ScreenSaver01_BNK'
    BootSequences(0)=(Screen=SCX_glow_material'03_Bank_Tex.Electronics.PC_Loading01_BNK',Sound=None,Time=1.000000)
    Begin Object Class=ComputerTrigger Name=ComputerTrigger
        PatternEvent=(EventType=GOEV_Trigger,PatternID="LobSec",PatternLabel="LasersOffLobbySecurity",InstigatorType=ITYPE_NoRestriction,SendJustOnce=False)
        AccessName="Deactivate Laser Grid"
    End Object
    NormalAccess(0)=ComputerTrigger'EchelonGameObject.ComputerTrigger'
    DamagedMeshes(0)=(StaticMesh=StaticMesh'03_Bank_OBJ.Electronics.Lobby_SmallComputerB_BNK',CollPrimMesh=StaticMesh'03_Bank_OBJ.Electronics.Lobby_SmallComputer_BNK_COL',Percent=0.000000)
    ShatterSound=Sound'SCx_DestroyableObject.Play_random_SFX_Screen_Dest'
    StopMalfuncSounds(0)=Sound'SCX_Dysfunction.Stop_random_Sfx_Dys_GenElec'
    PlayMalfuncSounds(0)=Sound'SCX_Dysfunction.Play_random_Sfx_Dys_GenElec'
    MalfunctionMaskingIntensity=SM_MediumMasking
    InitialState="s_InUse"
    StaticMesh=StaticMesh'03_Bank_OBJ.Electronics.Lobby_SmallComputer_BNK'
    DrawScale=1.300000
    CollisionPrimitive=StaticMesh'03_Bank_OBJ.Electronics.Lobby_SmallComputer_BNK_COL'
    ColFlagPlayer=ECF_BlockCP
    ColFlagNPC=ECF_BlockCP
    ColFlagProj=ECF_BlockCP
    ColFlagNPCShot=ECF_BlockCP
    ColFlagNPCVision=ECF_BlockCP
}
