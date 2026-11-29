#include "cad/cad_engine.hpp"
#include "gui/app_window.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace {

void check_p15(bool cond, const char* expr, const char* file, int line) {
    if (!cond) {
        std::cerr << "[FAIL Phase 15] " << file << ":" << line << " -> " << expr << "\n";
        std::exit(1);
    }
}

#define TEST_P15_ASSERT(expr) check_p15((expr), #expr, __FILE__, __LINE__)

} // namespace

void run_editors_ed3_phase15_tests() {
    using namespace cypeclon;

    gui::AppWindow app;
    app.load_default_demo_project();
    TEST_P15_ASSERT(app.obra().abierta());
    TEST_P15_ASSERT(!app.obra().estructura().barras.empty());

    // =========================================================================
    // 1. A-040.1: Diálogo Modal Interactivo del Editor Avanzado de Pilares H.A.
    //    (`pilares_armaduras` — Diagrama N-My-Mz / Contorno de Bresler)
    // =========================================================================
    TEST_P15_ASSERT(app.execute_command("pilares_armaduras"));
    TEST_P15_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::EditorPilarHormigon);

    auto& dlg_pil = app.dlg_editor_pilar_hormigon();
    TEST_P15_ASSERT(!dlg_pil.pilar_draft().tramos.empty());
    TEST_P15_ASSERT(!dlg_pil.resumen_tramo().curva_interaccion_n_my.empty());
    TEST_P15_ASSERT(!dlg_pil.resumen_tramo().curva_interaccion_n_mz.empty());
    TEST_P15_ASSERT(dlg_pil.contorno_bresler_activo().size() >= 25);

    // Edición interactiva de sección, armaduras de esquinas, caras X/Y y estribos
    dlg_pil.set_dimensiones_seccion_m(0.45, 0.45);
    dlg_pil.set_armado_esquinas(4, 20);
    dlg_pil.set_armado_caras(2, 16, 2, 16);
    dlg_pil.set_estribos(10, 12.0, 8.0, 3, 3);
    dlg_pil.recalcular_en_vivo(app.obra(), app.last_solver_summary());
    TEST_P15_ASSERT(dlg_pil.resumen_tramo().area_acero_dispuesta_cm2 > 25.0);
    TEST_P15_ASSERT(dlg_pil.resumen_tramo().cuantia_geometrica_pct > 1.0);
    TEST_P15_ASSERT(!dlg_pil.diagnostico_en_vivo().empty());

    // Probar bloqueo/desbloqueo y dimensionamiento automático en vivo
    dlg_pil.set_bloqueado_armado(true);
    TEST_P15_ASSERT(dlg_pil.bloqueado_armado());
    dlg_pil.set_bloqueado_armado(false);
    dlg_pil.dimensionar_en_vivo(app.obra_mut(), app.last_solver_summary(), false);
    TEST_P15_ASSERT(app.confirm_editor_pilar_hormigon_dialog());
    TEST_P15_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::None);
    TEST_P15_ASSERT(!app.obra().estructura().pilares.empty());
    TEST_P15_ASSERT(std::abs(app.obra().estructura().pilares.front().tramos.front().ancho_x_m - 0.45) < 1e-6);

    // =========================================================================
    // 2. A-040.2: Diálogo Modal Interactivo del Editor Avanzado de Vigas/Pórticos H.A.
    //    (`pv_ed_editar_todos_portico` — Gráfica As,nec(x) vs As,disp(x), wk y Branson)
    // =========================================================================
    TEST_P15_ASSERT(app.execute_command("pv_ed_editar_todos_portico"));
    TEST_P15_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::EditorVigaPorticoHormigon);

    auto& dlg_vig = app.dlg_editor_viga_hormigon();
    TEST_P15_ASSERT(!dlg_vig.portico_draft().vanos.empty());
    TEST_P15_ASSERT(dlg_vig.resumen_vano().puntos_grafica.size() >= 15);

    dlg_vig.set_dimensiones_seccion_m(0.35, 0.60);
    dlg_vig.set_armadura_montaje(3, 16, 3, 16);
    dlg_vig.set_refuerzos_negativos(3, 20, 1.80, 3, 20, 1.80);
    dlg_vig.set_refuerzo_positivo_vano(3, 20);
    dlg_vig.set_armadura_piel(2, 12);
    dlg_vig.set_estribos(10, 2, 10.0, 15.0);
    dlg_vig.recalcular_en_vivo(app.obra(), app.last_solver_summary());

    TEST_P15_ASSERT(dlg_vig.resumen_vano().as_sup_disp_izq_cm2 > 14.0);
    TEST_P15_ASSERT(dlg_vig.resumen_vano().as_inf_disp_vano_cm2 > 14.0);
    TEST_P15_ASSERT(dlg_vig.resumen_vano().abertura_fisura_max_wk_mm >= 0.0);
    TEST_P15_ASSERT(dlg_vig.resumen_vano().flecha_activa_admisible_mm > 0.0);
    TEST_P15_ASSERT(!dlg_vig.diagnostico_en_vivo().empty());

    TEST_P15_ASSERT(app.confirm_editor_viga_hormigon_dialog());
    TEST_P15_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::None);
    TEST_P15_ASSERT(!app.obra().estructura().porticos_vigas.empty());
    TEST_P15_ASSERT(std::abs(app.obra().estructura().porticos_vigas.front().vanos.front().canto_total_h_m - 0.60) < 1e-6);

    // =========================================================================
    // 3. A-040.3: Diálogo Modal Interactivo del Editor de Uniones Soldadas y Atornilladas
    //    (`ued_editar` — Chapa frontal, Tornillería M12..M36 8.8/10.9, Soldaduras, Curva M-phi y Despiece 3D)
    // =========================================================================
    TEST_P15_ASSERT(app.execute_command("ued_editar"));
    TEST_P15_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::EditorUnionMetalica);

    auto& dlg_uni = app.dlg_editor_union_metalica();
    TEST_P15_ASSERT(gui::DialogoEditorUnionMetalica::diametros_tornillos_disponibles().size() == 8);

    dlg_uni.set_es_atornillada(true);
    dlg_uni.set_chapa_frontal_mm(260.0, 480.0, 22.0);
    dlg_uni.set_cartela_inferior(true, 400.0, 220.0);
    dlg_uni.set_tornilleria("M24", connections::ClaseAceroTornillo::Clase_10_9, 4, 2, true, 95.0, 110.0);
    dlg_uni.set_garganta_soldadura_mm(9.0);
    dlg_uni.comprobar_en_vivo(app.obra(), app.last_solver_summary());

    TEST_P15_ASSERT(std::abs(dlg_uni.chapa_ancho_mm() - 260.0) < 1e-6);
    TEST_P15_ASSERT(std::abs(dlg_uni.chapa_espesor_mm() - 22.0) < 1e-6);
    TEST_P15_ASSERT(dlg_uni.diametro_tornillo() == "M24");
    TEST_P15_ASSERT(dlg_uni.clase_tornillo() == connections::ClaseAceroTornillo::Clase_10_9);
    TEST_P15_ASSERT(dlg_uni.filas_tornillos() == 4);
    TEST_P15_ASSERT(dlg_uni.columnas_tornillos() == 2);
    TEST_P15_ASSERT(dlg_uni.tornillos_pretensados());
    TEST_P15_ASSERT(std::abs(dlg_uni.garganta_soldadura_mm() - 9.0) < 1e-6);
    TEST_P15_ASSERT(dlg_uni.rigidez_rotacional_activa().rigidez_inicial_sj_ini_knm_rad > 0.0);
    TEST_P15_ASSERT(dlg_uni.rigidez_rotacional_activa().rigidez_secante_propuesta_sj_knm_rad > 0.0);
    TEST_P15_ASSERT(!dlg_uni.rigidez_rotacional_activa().curva_rotacion_mrad_momento_knm.empty());
    TEST_P15_ASSERT(!dlg_uni.union_actual().prismas_3d.empty());
    TEST_P15_ASSERT(!dlg_uni.diagnostico_en_vivo().empty());

    TEST_P15_ASSERT(app.confirm_editor_union_metalica_dialog());
    TEST_P15_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::None);

    // =========================================================================
    // 4. A-041.1: Gestión Interactiva Completa de Proyectos `.ed3`
    //    (`Archivo_Guardar`, `Archivo_GuardarComo`, `Archivo_GestionArchivos`)
    // =========================================================================
    const std::filesystem::path tmp_ed3_a = "test_a041_proyecto_nave.ed3";
    const std::filesystem::path tmp_ed3_b = "test_a041_proyecto_copia.ed3";

    TEST_P15_ASSERT(app.execute_command("Archivo_GestionArchivos"));
    TEST_P15_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::GestionArchivosEd3);
    app.dlg_gestion_archivos_ed3().set_ruta_fichero_ed3(tmp_ed3_a.string());
    app.dlg_gestion_archivos_ed3().set_descripcion_obra("Obra de prueba Fase 15 A-041");
    TEST_P15_ASSERT(app.confirm_gestion_archivos_ed3_save());
    TEST_P15_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::None);
    TEST_P15_ASSERT(std::filesystem::exists(tmp_ed3_a));
    TEST_P15_ASSERT(!app.welcome_screen().ultimos_ficheros().empty());
    TEST_P15_ASSERT(app.welcome_screen().ultimos_ficheros().front().display_path.find("test_a041_proyecto_nave.ed3") != std::string::npos);

    // Guardar como en un segundo fichero .ed3 y volver a abrir el primero tras cerrar la obra
    const std::size_t n_barras_orig = app.obra().estructura().barras.size();
    TEST_P15_ASSERT(app.save_active_obra_ed3_as(tmp_ed3_b));
    TEST_P15_ASSERT(std::filesystem::exists(tmp_ed3_b));
    TEST_P15_ASSERT(app.execute_command("Archivo_Guardar"));

    app.close_active_obra();
    TEST_P15_ASSERT(!app.obra().abierta());

    TEST_P15_ASSERT(app.execute_command("Archivo_GestionArchivos"));
    app.dlg_gestion_archivos_ed3().set_ruta_fichero_ed3(tmp_ed3_a.string());
    TEST_P15_ASSERT(app.confirm_gestion_archivos_ed3_open());
    TEST_P15_ASSERT(app.obra().abierta());
    TEST_P15_ASSERT(app.obra().estructura().barras.size() == n_barras_orig);

    std::remove(tmp_ed3_a.string().c_str());
    std::remove(tmp_ed3_b.string().c_str());

    // =========================================================================
    // 5. A-041.2: Cursor Puntual de Lectura sobre Barras (`mar3dbarra_esfuerzos_en_posicion`)
    //    y Menú Contextual en el Lienzo 3D
    // =========================================================================
    app.load_default_demo_project();
    const std::uint32_t first_bar_id = app.obra().estructura().barras.front().id;
    const double bar_len = app.obra().longitud_barra_m(first_bar_id);

    TEST_P15_ASSERT(app.execute_command("mar3dbarra_esfuerzos_en_posicion"));
    TEST_P15_ASSERT(app.cursor_lectura_barra_activo());
    const auto reading_mid = app.query_bar_cursor_at_abscissa(first_bar_id, 0.5 * bar_len);
    TEST_P15_ASSERT(reading_mid.has_value());
    TEST_P15_ASSERT(reading_mid->barra_id == first_bar_id);
    TEST_P15_ASSERT(std::abs(reading_mid->x_rel - 0.5) < 1e-6);
    TEST_P15_ASSERT(!app.bar_cursor_tooltip_text().empty());
    TEST_P15_ASSERT(app.bar_cursor_tooltip_text().find("Barra B") != std::string::npos);

    // Mover el cursor en el viewport OpenGL sobre el centro de la primera barra
    const int vw = 1200;
    const int vh = 800;
    const auto* av = app.mdi_manager().active_view();
    TEST_P15_ASSERT(av != nullptr);
    const core::Vec3d scr_bar = av->camera.world_to_screen(reading_mid->coordenada_3d_m, vw, vh);
    app.update_viewport_cursor(
        static_cast<int>(std::round(scr_bar.x)),
        static_cast<int>(std::round(scr_bar.y)),
        vw, vh);
    TEST_P15_ASSERT(app.last_bar_cursor_reading().has_value());

    // Menú contextual en el lienzo 3D sobre la barra y ejecución de opción
    app.cancel_interactive_tool_step();
    TEST_P15_ASSERT(app.open_viewport_context_menu(
        static_cast<int>(std::round(scr_bar.x)),
        static_cast<int>(std::round(scr_bar.y)),
        vw, vh));
    TEST_P15_ASSERT(app.context_menu_3d().visible);
    TEST_P15_ASSERT(!app.context_menu_3d().items.empty());
    TEST_P15_ASSERT(app.execute_context_menu_item(0));
    TEST_P15_ASSERT(!app.context_menu_3d().visible);
}
