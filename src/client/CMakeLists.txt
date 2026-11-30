# Client libraries. The graphics layer is a plugin DLL (mirrors the original exe + s2NN_r.dll design).
# DllExportAbi.cpp/DllExport.cpp are the exe-side services the plugin calls back into (the original's "DllExport.dll" = the exe's own
# exports): the 53 exact-mangled names are exported from every exe that links this library (SwgClient_r.exe, gl_api_conformance).
add_subdirectory(graphics/dpvs)             # swg_client_dpvs (DPVS import bridge: third-party dpvs.dll bound at run time)
add_subdirectory(graphics/core)             # swg_client_graphics_core (the exe's clientGraphics classes: Graphics, Texture, buffers)
add_subdirectory(graphics/shader)           # swg_client_shader (shader templates, StaticShader, Material, effects/implementations)
add_subdirectory(graphics/core/render)      # swg_client_graphics_render (ShaderPrimitive, ShaderPrimitiveSorter, Camera)
add_subdirectory(graphics/shader/customizable)   # swg_client_customizable_shader (CustomizableShaderTemplate 'CSHD', CustomizableShader)
add_subdirectory(textureRenderer)           # swg_client_texture_renderer (TextureRendererList / Manager / ShaderPrimitive / Setup)
add_subdirectory(blueprintTextureRenderer)  # swg_client_blueprint_texture_renderer (.trt BlueprintTextureRendererTemplate / renderers / ConfigClientTextureRenderer)
add_subdirectory(graphics/shaderPrimitiveSet)   # swg_client_shader_primitive_set (ShaderPrimitiveSetTemplate / ShaderPrimitiveSet: the drawable part of .msh)
add_subdirectory(graphics/renderWorld)       # swg_client_render_world (RenderWorld, RenderWorldCommander, Light, PortalAppearance, DPVS cell / portal hooks)
add_subdirectory(graphics/ClientGraphics)   # swg_client_graphics (exe side)
add_subdirectory(graphics/Direct3d9)         # recon_s207_r.dll (plugin side)

# clientGame object classes on sharedObject (ClientObject, TangibleObject ...) and the Client*ObjectTemplate createObject layer.
add_subdirectory(game/object)
add_subdirectory(game/objectTemplate)

# clientObject appearances of the static world (MeshAppearance, DetailAppearance, ComponentAppearance + templates, SetupClientObject subset).
add_subdirectory(object)

# clientObject special appearances / objects / shadows (Sprite, Ribbon, Beam, Trail, Marker, HardpointObject, TimerObject, ShadowManager ...) -- after object.
add_subdirectory(objectSpecial)

# ClientWorld on the sharedObject World (sphere tree lists, notifications, queries) -- after the object classes.
add_subdirectory(game/world)

# Login / character-select network flow (state machine over the SOE UdpLibrary + GameNetworkMessages).
add_subdirectory(game/network)

# clientGame cameras (RenderWorldCamera, GameCamera, FreeCamera, FreeChaseCamera), ConfigClientGame camera keys, InputScheme ground input map.
add_subdirectory(game/camera)

# Procedural terrain tools (terrain_heightmap).
add_subdirectory(terrain)

# Static appearance asset loaders (apt/msh/lod/cmp/sht/eft/dds/psh/vsh) -- Assets/Rendering worker.
add_subdirectory(appearance)

# The clientGame application layer: Game, Scene / NetworkScene / GroundScene, SetupClientGame, the terrain renderer glue, the captured stream replay.
# After game/network, game/camera, terrain, object and graphics.
add_subdirectory(game/core)

# UI library core (the external "ui" library: UIBaseObject, UILoader, UIPage, UIWidget).
add_subdirectory(ui)

# UI data and list widgets (UIData*, UIList, UITableModel*): after ui.
add_subdirectory(uiData)
add_subdirectory(uiMenu)                    # swg_client_ui_menu (radial / popup menus, tabbed pane, tab set, dropdown box and their styles): after uiData

# UI <-> engine bridge (CuiLayer canvases / factories, CuiManager install); after ui, graphics/core, graphics/shader and src/shared/localization.
add_subdirectory(userInterface)

# HUD basics and the radial menu: CuiWorkspace, CuiRadialMenuManager, CuiMenuInfoHelper, SwgCuiHud / SwgCuiHudGround / SwgCuiStatusGround; after userInterface and uiMenu.
add_subdirectory(swgUserInterface/hud)

# SwgCui login / character-select screens and the CuiLoginManager / CuiCachedAvatarManager data layer: after userInterface and uiData.
add_subdirectory(swgUserInterface/login)
