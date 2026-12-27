#ifndef ENGINE_CLIENT_BACKEND_METAL_METAL_SHADER_MANIFEST_H
#define ENGINE_CLIENT_BACKEND_METAL_METAL_SHADER_MANIFEST_H

#include <array>

// 逻辑 shader family 必须在 OpenGL、Vulkan 和 Metal 资源中保持可追踪。
struct SMetalShaderFamilyManifest
{
	const char *m_pOpenGLName;
	const char *m_pVulkanName;
};

inline constexpr std::array<SMetalShaderFamilyManifest, 13> g_aMetalShaderFamilies{{
	{"prim", "prim"},
	{"pipeline", "prim3d"},
	{"text", "text"},
	{"tile", "tile"},
	{"tile_border", "tile_border"},
	{"quad", "quad"},
	{"primex", "primex"},
	{"spritemulti", "spritemulti"},
	{"procedural_ring", "procedural_ring"},
	{"procedural_entities", "procedural_entities"},
	{"rounded_rect_sdf", "rounded_rect_sdf"},
	{"media_island_sdf", "media_island_sdf"},
	{"gaussian_blur", "gaussian_blur"},
}};

inline constexpr std::array<const char *, 30> g_aMetalShaderEntrypoints{{
	"exclient_vertex",
	"exclient_fragment",
	"exclient_textured_fragment",
	"exclient_procedural_ring_fragment",
	"exclient_procedural_entity_vertex",
	"exclient_procedural_entity_fragment",
	"exclient_rounded_rect_sdf_fragment",
	"exclient_media_island_sdf_fragment",
	"exclient_gaussian_blur_fragment",
	"exclient_tex_array_vertex",
	"exclient_tex_array_fragment",
	"exclient_text_fragment",
	"exclient_tile_vertex",
	"exclient_tile_border_vertex",
	"exclient_tile_plain_vertex",
	"exclient_tile_fragment",
	"exclient_tile_textured_fragment",
	"exclient_tile_border_textured_fragment",
	"exclient_quad_vertex_grouped",
	"exclient_quad_vertex_ungrouped",
	"exclient_quad_plain_vertex_grouped",
	"exclient_quad_plain_vertex_ungrouped",
	"exclient_quad_fragment",
	"exclient_quad_textured_fragment",
	"exclient_quad_container_ex_vertex",
	"exclient_quad_container_ex_fragment",
	"exclient_quad_container_ex_textured_fragment",
	"exclient_sprite_multiple_vertex",
	"exclient_sprite_multiple_fragment",
	"exclient_sprite_multiple_textured_fragment",
}};

#endif
