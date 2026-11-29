#include "gui/app_window.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

namespace {

void check_p17(bool cond, const char* expr, const char* file, int line) {
    if (!cond) {
        std::cerr << "[FAIL Phase 17] " << file << ":" << line << " -> " << expr << "\n";
        std::exit(1);
    }
}

#define TEST_ASSERT(expr) check_p17((expr), #expr, __FILE__, __LINE__)

// ============================================================================
// 1. A-046 (P-18.1 / T-031): Selección por Rectángulo Ventana/Captura en Lienzo 3D
//    (`CadPicker::select_box`) y Operaciones por Lotes sobre Selección Múltiple
// ============================================================================
void test_box_selection_and_batch_operations_a046() {
    using namespace cypeclon;
    using namespace cypeclon::gui;

    AppWindow app;
    app.load_default_demo_project();
    TEST_ASSERT(app.obra().abierta());

    const int vw = 1200;
    const int vh = 800;

    // 1.1 Selección por Ventana (Izquierda -> Derecha: x1 >= x0 => WindowInside)
    app.begin_selection_box(10, 10);
    TEST_ASSERT(app.selection_box_state().dragging);
    app.update_selection_box(vw - 10, vh - 10);
    const std::size_t count_window = app.finish_selection_box(vw - 10, vh - 10, vw, vh, false);
    TEST_ASSERT(!app.selection_box_state().dragging);
    TEST_ASSERT(count_window > 5);
    TEST_ASSERT(app.selected_entities().size() == count_window);

    const auto sel_bar_ids = app.selected_entity_ids(cad::EntityKind::Barra);
    const auto sel_node_ids = app.selected_entity_ids(cad::EntityKind::Nudo);
    TEST_ASSERT(!sel_bar_ids.empty());
    TEST_ASSERT(!sel_node_ids.empty());
    TEST_ASSERT(app.is_entity_selected(cad::EntityKind::Barra, sel_bar_ids.front()));

    // 1.2 Selección por Captura (Derecha -> Izquierda: x1 < x0 => CrossingCapture)
    app.clear_selection();
    TEST_ASSERT(app.selected_entities().empty());
    const std::size_t count_crossing = app.select_entities_in_box(
        vw - 50.0, vh - 50.0, 50.0, 50.0, vw, vh,
        cad::SelectionBoxMode::AutoByDragDirection, false);
    TEST_ASSERT(count_crossing > 5);

    // 1.3 Vista 3D parcial de elementos seleccionados, Listado y Exportación CSV
    const std::size_t views_before = app.mdi_manager().views().size();
    app.execute_command("Obra_Vista3DSeleccionPiezas");
    TEST_ASSERT(app.mdi_manager().views().size() == views_before + 1);
    app.execute_command("Obra_ListadoElementosSeleccionados");
    TEST_ASSERT(app.last_exported_payload().find("LISTADO DE ELEMENTOS SELECCIONADOS") != std::string::npos);
    app.execute_command("Obra_ExportacionCSVElementosSeleccionados");
    TEST_ASSERT(app.last_exported_payload().find("TIPO;ID;REFERENCIA;PERFIL_O_ESPESOR") != std::string::npos);

    // 1.4 Operaciones por lotes sobre múltiples barras seleccionadas (Perfil, Material, Pandeo, Flecha, Empotramiento, Agrupación)
    const auto bar_ids = app.selected_entity_ids(cad::EntityKind::Barra);
    TEST_ASSERT(bar_ids.size() >= 4);

    app.execute_command("Barra_Describir");
    TEST_ASSERT(app.active_modal_dialog() == ActiveModalDialog::BarraDescribirPerfil);
    TEST_ASSERT(app.dlg_describir_barra().target_barra_ids().size() == bar_ids.size());
    app.dlg_describir_barra().seleccionar_perfil(app.obra(), "IPE 360");
    app.dlg_describir_barra().seleccionar_material("S355");
    TEST_ASSERT(app.confirm_active_node_or_bar_modal_dialog());
    for (std::uint32_t bid : bar_ids) {
        const auto* b = app.obra().find_barra(bid);
        TEST_ASSERT(b != nullptr);
        TEST_ASSERT(b->perfil == "IPE 360");
        TEST_ASSERT(b->material == "S355");
    }

    // Pandeo por lotes
    app.execute_command("Barra_Pandeo");
    TEST_ASSERT(app.active_modal_dialog() == ActiveModalDialog::BarraPandeo);
    TEST_ASSERT(app.dlg_pandeo_barra().target_barra_ids().size() == bar_ids.size());
    app.dlg_pandeo_barra().datos_mut().modo_xy = model::ModoCalculoPandeo::CoeficienteBetaUsuario;
    app.dlg_pandeo_barra().datos_mut().beta_xy = 1.35;
    TEST_ASSERT(app.confirm_active_node_or_bar_modal_dialog());
    for (std::uint32_t bid : bar_ids) {
        const auto* b = app.obra().find_barra(bid);
        TEST_ASSERT(b != nullptr && std::abs(b->pandeo.beta_xy - 1.35) < 1e-6);
    }

    // Agrupar barras seleccionadas por lotes
    app.execute_command("Barra_Agrupar");
    const std::uint32_t grp0 = app.obra().find_barra(bar_ids[0])->agrupacion_id;
    TEST_ASSERT(grp0 > 0);
    for (std::uint32_t bid : bar_ids) {
        TEST_ASSERT(app.obra().find_barra(bid)->agrupacion_id == grp0);
    }

    // 1.5 Borrado por lotes con soporte transaccional Undo/Redo
    const std::size_t bars_before_del = app.obra().estructura().barras.size();
    const std::size_t removed = app.delete_selected_entities();
    TEST_ASSERT(removed > 0);
    TEST_ASSERT(app.obra().estructura().barras.size() < bars_before_del);
    TEST_ASSERT(app.undo_last_action());
    TEST_ASSERT(app.obra().estructura().barras.size() == bars_before_del);
}

// ============================================================================
// 2. A-047 (P-18.2 / T-032): Diálogos Modales Interactivos de Propiedades de
//    Láminas MEF y Gestión de Biblioteca de Perfiles y Catálogos
// ============================================================================
void test_shell_properties_and_profile_library_dialogs_a047() {
    using namespace cypeclon;
    using namespace cypeclon::gui;

    AppWindow app;
    app.load_default_demo_project();
    TEST_ASSERT(!app.obra().estructura().laminas.empty());
    const std::uint32_t lam_id = app.obra().estructura().laminas.front().id;

    // 2.1 Diálogo Modal de Propiedades de Láminas MEF (`DialogoPropiedadesLaminaMef`)
    app.execute_command("lamef_desc_seccion");
    TEST_ASSERT(app.active_modal_dialog() == ActiveModalDialog::PropiedadesLaminaMef);

    auto& dlam = app.dlg_propiedades_lamina_mef();
    dlam.set_espesor_mm(250.0); // 0.25 m
    dlam.set_familia(model::FamiliaMaterialLamina::Hormigon);
    dlam.set_material("HA-30");
    dlam.set_enrase(model::EnraseLamina::CaraSuperior);
    dlam.set_desfase_z_mm(15.0);
    dlam.set_angulo_ejes_locales_deg(30.0);
    dlam.set_tamano_max_triangulo_m(1.80);
    dlam.factores_rigidez_mut().flexion_x = 0.85;
    dlam.factores_rigidez_mut().flexion_y = 0.85;
    dlam.set_vinculacion_exterior_arista(0, model::VinculacionExterior::Empotrado);
    dlam.set_vinculacion_interior_arista(1, model::TipoVinculacionInterior::Articulado);
    const std::size_t bandas_prev = dlam.bandas_integracion().size();
    dlam.add_banda_integracion("Banda Central X", {0.0, 6.0, 0.0}, {16.0, 6.0, 0.0}, 1.50);
    TEST_ASSERT(dlam.bandas_integracion().size() == bandas_prev + 1);

    app.confirm_propiedades_lamina_mef_dialog();
    TEST_ASSERT(app.active_modal_dialog() == ActiveModalDialog::None);

    const auto* lam = app.obra().find_lamina(lam_id);
    TEST_ASSERT(lam != nullptr);
    TEST_ASSERT(std::abs(lam->espesor_m - 0.25) < 1e-6);
    TEST_ASSERT(lam->material == "HA-30");
    TEST_ASSERT(lam->enrase == model::EnraseLamina::CaraSuperior);
    TEST_ASSERT(std::abs(lam->desfase_z_m - 0.015) < 1e-6);
    TEST_ASSERT(std::abs(lam->angulo_giro_ejes_rad - 30.0 * 3.14159265358979323846 / 180.0) < 1e-4);
    TEST_ASSERT(std::abs(lam->factores_rigidez.flexion_x - 0.85) < 1e-6);
    TEST_ASSERT(!lam->bandas_integracion.empty());
    TEST_ASSERT(!lam->malla.triangulos.empty());

    // 2.2 Diálogo Modal de Gestión de Biblioteca de Perfiles y Catálogos (`DialogoBibliotecaPerfiles`)
    app.execute_command("Gestion_biblioteca_perfiles");
    TEST_ASSERT(app.active_modal_dialog() == ActiveModalDialog::BibliotecaPerfiles);

    auto& dbib = app.dlg_biblioteca_perfiles();
    dbib.set_borrador_referencia_y_serie("IPE 450 CUSTOM", "IPE");
    dbib.set_borrador_dimensiones_mm(450.0, 190.0, 9.4, 14.6, 21.0);
    TEST_ASSERT(dbib.perfil_borrador().area_m2() > 0.0080);
    TEST_ASSERT(dbib.registrar_perfil_en_obra(app.obra_mut()));
    TEST_ASSERT(app.obra().estructura().biblioteca_perfiles.find_profile("IPE 450 CUSTOM") != nullptr);

    // Importar catálogos oficiales de fabricantes (ArcelorMittal, Brausa, MetalPerf)
    const std::size_t added_arcelor = dbib.importar_catalogo_fabricante(app.obra_mut(), std::size_t(0));
    const std::size_t added_brausa  = dbib.importar_catalogo_fabricante(app.obra_mut(), std::size_t(1));
    const std::size_t added_mperf   = dbib.importar_catalogo_fabricante(app.obra_mut(), std::size_t(2));
    TEST_ASSERT(added_arcelor == 3);
    TEST_ASSERT(added_brausa == 3);
    TEST_ASSERT(added_mperf == 2);
    TEST_ASSERT(app.obra().estructura().biblioteca_perfiles.find_profile("HD 320x127") != nullptr);
    TEST_ASSERT(app.obra().estructura().biblioteca_perfiles.find_profile("ZB 200x2.5") != nullptr);
    TEST_ASSERT(app.obra().estructura().biblioteca_perfiles.find_profile("MP-OM 160x2.5") != nullptr);

    app.confirm_biblioteca_perfiles_dialog();
    TEST_ASSERT(app.active_modal_dialog() == ActiveModalDialog::None);
}

// ============================================================================
// 3. A-048 (P-18.3 / T-033): Animación en Tiempo Real de Deformada 3D / Modos
//    de Vibración Sísmicos / Modos de Pandeo y Gestión de Capas/Referencias 3D
// ============================================================================
void test_harmonic_animation_and_layers_references_a048() {
    using namespace cypeclon;
    using namespace cypeclon::gui;

    AppWindow app;
    app.load_default_demo_project();
    TEST_ASSERT(!app.last_deformed_scene().barras_deformadas.empty());

    // 3.1 Reproductor de animación armónica en tiempo real sin(omega * t)
    TEST_ASSERT(!app.animation_player().playing);
    app.start_deformed_animation();
    TEST_ASSERT(app.animation_player().playing);

    // Al iniciar, phase_rad = pi/2 (90°), sin(pi/2) = +1.0 -> deformación máxima positiva
    const auto p_peak = app.active_animated_deformed_scene().barras_deformadas.front().puntos.back().pos_deformada_escalada_m;

    // Avanzar 1.0 segundo (omega = pi rad/s -> d_phase = pi) hasta 3*pi/2 (270°), sin(3*pi/2) = -1.0 -> deformación invertida
    app.advance_deformed_animation_dt(1.0);
    const auto p_trough = app.active_animated_deformed_scene().barras_deformadas.front().puntos.back().pos_deformada_escalada_m;
    const auto p_orig   = app.active_animated_deformed_scene().barras_deformadas.front().puntos.back().pos_indeformada_m;

    const core::Vec3d disp_peak   = p_peak - p_orig;
    const core::Vec3d disp_trough = p_trough - p_orig;
    TEST_ASSERT(disp_peak.norm() > 1e-4);
    TEST_ASSERT((disp_peak + disp_trough).norm() < 1e-4);

    app.step_deformed_animation(0.5235987755982988);
    app.set_deformed_animation_speed(2.0);
    TEST_ASSERT(std::abs(app.animation_player().speed_multiplier - 2.0) < 1e-6);
    app.pause_deformed_animation();
    TEST_ASSERT(!app.animation_player().playing);

    // 3.2 Diálogo Modal de Gestión de Capas y Referencias 3D (`DialogoGestionCapasReferencias`)
    app.execute_command("Planos_Referencias");
    TEST_ASSERT(app.active_modal_dialog() == ActiveModalDialog::GestionCapasReferencias);

    auto& dcap = app.dlg_gestion_capas_referencias();
    const std::size_t layers_before = dcap.capas().size();
    dcap.add_nueva_capa("Correas Cubierta", 0x10B981);
    TEST_ASSERT(dcap.capas().size() == layers_before + 1);
    dcap.set_capa_color_rgb(dcap.selected_index(), 0xF59E0B);
    dcap.toggle_capa_bloqueada(dcap.selected_index());
    dcap.referencias_mut().mostrar_numeracion_nudos = true;
    dcap.referencias_mut().mostrar_longitud_barras = true;
    dcap.referencias_mut().prefijo_pilares = "PIL-";
    dcap.referencias_mut().prefijo_vigas = "PORT-";

    app.confirm_gestion_capas_referencias_dialog();
    TEST_ASSERT(app.active_modal_dialog() == ActiveModalDialog::None);
    TEST_ASSERT(app.obra().estructura().capas.size() == layers_before + 1);
    TEST_ASSERT(app.obra().estructura().capas.back().nombre == "Correas Cubierta");
    TEST_ASSERT(app.obra().estructura().capas.back().color_rgb == 0xF59E0B);
    TEST_ASSERT(app.obra().estructura().capas.back().bloqueada);
}

} // namespace

void run_phase17_selection_shells_anim_tests() {
    test_box_selection_and_batch_operations_a046();
    test_shell_properties_and_profile_library_dialogs_a047();
    test_harmonic_animation_and_layers_references_a048();
}
