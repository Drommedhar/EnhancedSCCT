class ETelevision extends EGameplayObjectDisplay;

event SetDefaults()
{
	if (StaticMesh == None || StaticMesh.Name == 'g_o')
		SetStaticMesh(StaticMesh(DynamicLoadObject("06_Hokkaido_OBJ.Furnitures.TV_HOK", class'StaticMesh')));

	if (DamagedMeshes.Length == 0)
	{
		DamagedMeshes.Insert(0, 1);
		DamagedMeshes[0].StaticMesh = StaticMesh(DynamicLoadObject("06_Hokkaido_OBJ.Furnitures.TV_OFF_HOK", class'StaticMesh'));
		DamagedMeshes[0].Percent = 100.000000;
	}
	if (MalfunctionMaterial == None)
		MalfunctionMaterial = SCX_glow_material(DynamicLoadObject("06_Hokkaido_Tex.furniture.TV_BEAM_HOK", class'SCX_glow_material'));
}

