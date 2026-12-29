/* OpenPlanet Engine - FreeType module list (TrueType + auto-hinter + mono rasterizer only)
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 * Selected with FT_CONFIG_MODULES_H, see CMakeLists.txt. */
FT_USE_MODULE( FT_Driver_ClassRec, tt_driver_class )
FT_USE_MODULE( FT_Module_Class, autofit_module_class )
FT_USE_MODULE( FT_Renderer_Class, ft_raster1_renderer_class )
FT_USE_MODULE( FT_Module_Class, sfnt_module_class )
FT_USE_MODULE( FT_Module_Class, psnames_module_class )
