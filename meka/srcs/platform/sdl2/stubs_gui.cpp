//-----------------------------------------------------------------------------
// MEKA PS5 - platform/sdl2/stubs_gui.cpp
// Stubs para simbolos de GUI/debugger/applets excluidos do build do player,
// mas ainda referenciados pelo nucleo retido. Cada stub preserva a logica
// NAO-GUI essencial e torna o resto um no-op. So compila sob -DMEKA_SDL2.
//
// Os tipos vem de shared.h (gui.h inclui o subsistema de GUI) + inputs_c.h.
//-----------------------------------------------------------------------------
#ifdef MEKA_SDL2

#include "shared.h"   // ja traz gui.h (GUI), skin.h, data.h, inputs.h...
#include "inputs_c.h"
// Headers de tipos dos applets/debugger NAO puxados por shared.h/gui.h.
// Nenhum deles tem #include interno, entao nao ha risco de re-inclusao.
#include "debugger.h"       // t_debugger, t_debugger_value, t_debugger_eval_value_format
#include "desktop.h"        // t_desktop
#include "app_filebrowser.h"// t_filebrowser
#include "app_palview.h"    // t_app_palette_viewer
#include "textbox.h"        // t_app_messages (tem include guard)

//=============================================================================
// Globais que viviam nos modulos de GUI/debugger (dados inertes no player)
//=============================================================================
t_debugger            Debugger;
t_gui                 gui;
t_gui_status_bar      g_gui_status;
t_desktop             Desktop;
t_filebrowser         FB;
t_app_palette_viewer  PaletteViewer;
t_app_messages        TB_Message;
t_gui_menus_id        menus_ID;
ALLEGRO_COLOR         SkinCurrent_NativeColorTable[SKIN_COLOR_MAX_];

//=============================================================================
// Applet de configuracao de inputs (inputs_c.cpp, excluido)
//=============================================================================
t_app_inputs_config Inputs_CFG;

// Troca de periferico: logica real preservada (sem o desenho da GUI).
void Inputs_CFG_Peripheral_Change(int Player, t_input_peripheral Periph)
{
    Inputs.Peripheral[Player] = Periph;
    Inputs_Peripheral_Change_Update();
}
void Inputs_CFG_Peripherals_Draw() {}
void Inputs_CFG_Update(t_app_inputs_config* /*app*/) {}

//=============================================================================
// Debugger (desligado no player) - hooks sao no-op
//=============================================================================
void Debugger_Init_Values(void) {}
void Debugger_MachineReset(void) {}
void Debugger_MediaReload(void) {}
void Debugger_Switch(void) {}
void Debugger_InputParseCommand(char* /*line*/) {}
void Debugger_Printf(const char* /*format*/, ...) {}
int  Debugger_Hook(Z80* /*R*/) { return 0; }
void Debugger_RasterLine_Hook(int /*line*/) {}
void Debugger_RdVRAM_Hook(int /*addr*/, u8 /*value*/) {}
void Debugger_WrVRAM_Hook(int /*addr*/, u8 /*value*/) {}
void Debugger_WrPRAM_Hook(int /*addr*/, u8 /*value*/) {}
bool Debugger_Eval_ParseConstant(const char* /*value*/, t_debugger_value* /*result*/,
                                 t_debugger_eval_value_format /*fmt*/) { return false; }

//=============================================================================
// GUI / desktop / menus (sem GUI no player)
//=============================================================================
void GUI_Init() {}
void GUI_Close() {}
void gui_update() {}
void gui_update_mouse() {}
void gui_draw() {}
void gui_relayout_all() {}
void gui_box_set_focus(t_gui_box* /*box*/) {}
void gui_menu_check(int /*menu_id*/, int /*n_entry*/) {}
void gui_menu_toggle_check(int /*menu_id*/, int /*n_entry*/) {}
void gui_menu_uncheck_all(int /*menu_id*/) {}
void gui_menu_uncheck_range(int /*menu_id*/, int /*start*/, int /*end*/) {}
void gui_menu_active_range(int /*active*/, int /*menu_id*/, int /*start*/, int /*end*/) {}
int  menu_add_item(int /*n_menu*/, const char* /*label*/, const char* /*hotkey*/,
                   int /*attr*/, t_menu_callback /*cb*/, void* /*user_data*/) { return 0; }
int  menu_add_menu(int /*n_menu*/, const char* /*label*/, int /*attr*/) { return 0; }

void Desktop_Close() {}
void gamebox_resize_all() {}
void gamebox_rename_all() {}

//=============================================================================
// Skins
//=============================================================================
void     Skins_Init_Values() {}
void     Skins_Init() {}
void     Skins_Background_Redraw() {}
void     Skins_SetSkinConfiguration(const char* /*skin_name*/) {}
// Blindado: devolve um t_skin estatico zerado (nunca NULL) com os char*
// apontando para string vazia. Evita deref de NULL no nucleo retido
// (ex.: config.cpp usa Skins_GetCurrentSkin()->name em Configuration_Save).
t_skin*  Skins_GetCurrentSkin()
{
    static char   s_empty[1] = { 0 };
    static t_skin s_skin = {};
    s_skin.name               = s_empty;
    s_skin.authors            = s_empty;
    s_skin.background_picture = s_empty;
    return &s_skin;
}

//=============================================================================
// Applets (file browser, tile/palette viewer, tech info, options, messages)
//=============================================================================
void FB_Init_2() {}
void FB_Close() {}
void FB_Switch() {}
void FB_Reload_Names() {}

void TileViewer_Init_Values() {}
void TileViewer_Switch() {}
void TileViewer_Configure_PaletteMax(int /*palette_max*/) {}

void PaletteViewer_Switch(void) {}
void PaletteViewer_SetPaletteSize(t_app_palette_viewer* /*pv*/, int /*palette_size*/) {}

void TechInfo_Switch(void) {}
void Options_Switch(void) {}
void MemoryViewers_MediaReload() {}

void TB_Message_Init_Values(void) {}
void TB_Message_Switch(void) {}
void TB_Message_Print(const char* /*line*/) {}

//=============================================================================
// Acoes de menu (layers / modo)
//=============================================================================
void Action_Switch_Layer_Background() {}
void Action_Switch_Layer_Sprites() {}
void Action_Switch_Mode() {}

#endif // MEKA_SDL2
