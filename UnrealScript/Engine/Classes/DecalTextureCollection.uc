//=============================================================================
// DecalTextureCollection: Abstract class
//=============================================================================
class DecalTextureCollection extends Object
	native;

struct native sSurfaceDecal
{
	var() ESurfaceType	surfType;
	var() VolumeTexture	decalTexture;
	var() float			ScaleFactor;
};

var	array<sSurfaceDecal> col_;

cpptext
{
	UDecalTextureCollection(){};
	const FsSurfaceDecal& getDecalTexture(ESurfaceType type) const
	{
		const FsSurfaceDecal* t=&col_(0);
		for (int i=0; i<col_.Num(); ++i)
			if (col_(i).surfType == type)
				return col_(i);
			else if (col_(i).surfType == SURFACE_Generic)
				t = &col_(i);
				
		return *t;
	}
}

