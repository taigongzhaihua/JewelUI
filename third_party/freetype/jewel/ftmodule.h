/* Trimmed FreeType module list for JewelUI.
 *
 * Pointed at through FT_CONFIG_MODULES_H, so the library only registers the
 * drivers and renderers listed here. The matching source files are compiled by
 * cmake/FreeType.cmake; anything not in both lists stays out of the binary:
 *
 *   drivers    TrueType/OpenType (tt), CFF/OpenType (cff), SFNT container,
 *              auto-hinter, PS names/aux/hinter, smooth + SDF rasterisers.
 *   left out   Type 1, CID, PFR, Type 42, Windows FNT, PCF, BDF, bzip2
 *              compressed containers and the mono raster. SVG-in-OpenType is
 *              still parsed: `ttsvg.c` ships inside `sfnt.c` and upstream enables
 *              FT_CONFIG_OPTION_SVG by default; no SVG renderer is registered.
 *
 * WOFF decompression is the one non-module piece that is always compiled in: the
 * SFNT driver links FT_Gzip_Uncompress for deflate streams (FreeType's bundled
 * zlib subset, no external dependency).
 *
 * Keep this list in sync with the sources in cmake/FreeType.cmake.
 */

/* This is an include fragment, not a standalone header: `src/base/ftinit.c`
 * defines FT_USE_MODULE (as an extern declaration, then as a table entry) right
 * before including it, and the FT_Module_Class types come from ftobjs.h. Editors
 * parse it on its own, where none of that exists, so give them an inert macro.
 * If the fallback ever wins in a real build the module table ends up empty and
 * tests/unit/text fails loudly, so it cannot hide a missing definition. */
#if !defined(FT_USE_MODULE)
#define FT_USE_MODULE(type, name)
#endif

FT_USE_MODULE( FT_Module_Class, autofit_module_class )
FT_USE_MODULE( FT_Driver_ClassRec, tt_driver_class )
FT_USE_MODULE( FT_Driver_ClassRec, cff_driver_class )
FT_USE_MODULE( FT_Module_Class, psaux_module_class )
FT_USE_MODULE( FT_Module_Class, psnames_module_class )
FT_USE_MODULE( FT_Module_Class, pshinter_module_class )
FT_USE_MODULE( FT_Module_Class, sfnt_module_class )
FT_USE_MODULE( FT_Renderer_Class, ft_smooth_renderer_class )
FT_USE_MODULE( FT_Renderer_Class, ft_sdf_renderer_class )
FT_USE_MODULE( FT_Renderer_Class, ft_bitmap_sdf_renderer_class )

/* EOF */
