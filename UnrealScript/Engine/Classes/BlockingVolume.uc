//=============================================================================
// BlockingVolume:  a bounding volume
// used to block certain classes of actors
// primary use is to provide collision for non-zero extent traces around static meshes 

//=============================================================================

class BlockingVolume extends Volume;

defaultproperties
{
    ColFlagPlayer=ECF_Block
    ColFlagHavok=ECF_Block
    ColFlagNPC=ECF_Block
    ColFlagCamera=ECF_Block
}
