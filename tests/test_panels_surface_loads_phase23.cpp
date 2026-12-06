#include "cad/cad_engine.hpp"
#include "codes/snow_ice_municipal_3d_engine.hpp"
#include "codes/wind_orography_3d_engine.hpp"
#include "gui/app_window.hpp"
#include "io/cypesave.hpp"
#include "model/obra.hpp"
#include "model/shells_panels_loads.hpp"
#include "solver/solver_engine.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

namespace {

void check_p23(bool cond, const char* expr, const char* file, int line) {
    if (!cond) {
        std::cerr << "[FAIL Phase 23] " << file << ":" << line << " -> " << expr << "\n";
        std::exit(1);
    }
}

#define P23_ASSERT(expr) check_p23((expr), #expr, __FILE__, __LINE__)

void init_empty_app(cypeclon::gui::AppWindow& app, const std::string& clave) {
    P23_ASSERT(app.execute_command("Archivo_Nuevo"));
    app.dlg_nueva_obra().set_nombre_fichero(clave);
    P23_ASSERT(app.confirm_dialogo_nueva_obra());
    app.wizard_nueva_obra().set_modo_seleccionado(cypeclon::gui::ModoCreacionNuevaObra::ObraVacia);
    P23_ASSERT(app.confirm_asistente_nueva_obra());
    P23_ASSERT(app.confirm_dialogo_datos_generales());
    P23_ASSERT(app.obra().abierta());
}

// Construye un marco cerrado de barras sobre un contorno 3D arbitrario y devuelve el ID del paño creado
std::uint32_t build_framed_panel_obra(
    cypeclon::model::Obra& obra,
    const std::vector<cypeclon::core::Vec3d>& poly,
    cypeclon::model::TipoRepartoPanyo tipo_rep,
    const cypeclon::core::Vec3d& dir_rep
) {
    using namespace cypeclon::model;
    std::vector<std::uint32_t> nids;
    nids.reserve(poly.size());
    for (const auto& p : poly) {
        const auto nid = obra.add_nudo(p, VinculacionExterior::Empotrado);
        nids.push_back(nid);
    }
    for (std::size_t i = 0; i < nids.size(); ++i) {
        obra.add_barra(nids[i], nids[(i + 1) % nids.size()], "IPE 240", "S275");
    }
    const auto pid = obra.add_panyo(poly, dir_rep);
    if (auto* pan = obra.find_panyo_mut(pid)) {
        pan->tipo_reparto = tipo_rep;
    }
    return pid;
}

// -----------------------------------------------------------------------------
// 1. Flujo CAD Poligonal 100% fiel (`nuevo_panyo`, `Lamina_Nueva`, snap en píxeles,
//    doble clic, clic derecho, Enter global, orientación post-cierre y detección de lazo cerrado)
// -----------------------------------------------------------------------------
void test_cad_polygon_closure_direction_and_closed_loop() {
    using namespace cypeclon;

    gui::AppWindow app;
    init_empty_app(app, "Obra_Fase23_CAD");
    app.set_cota_trabajo_actual_m(0.0);

    const int vw = 1280;
    const int vh = 800;
    auto* av = app.mdi_manager().active_view_mut();
    P23_ASSERT(av != nullptr);
    av->camera.set_preset_view("XY");
    // Alejar la cámara para que 11 píxeles equivalgan a > 0.60 m en mundo (> umbral antiguo 0.35 m)
    av->camera.zoom_extents(core::BBox3d{{-60.0, -60.0, -5.0}, {60.0, 60.0, 5.0}}, vw, vh);

    // 1A. Snap exacto en píxeles (<= 14 px) al primer vértice del polígono temporal
    app.execute_command("nuevo_panyo");
    P23_ASSERT(app.active_receptor_id() == "nuevo_panyo");

    app.apply_exact_coordinate_expression("0, 0, 0");
    app.apply_exact_coordinate_expression("12, 0, 0");
    app.apply_exact_coordinate_expression("12, 8, 0");
    app.apply_exact_coordinate_expression("0, 8, 0");
    P23_ASSERT(app.drawing_state().polygon_vertices.size() == 4);

    const core::Vec3d scr_v0 = av->camera.project_to_screen({0.0, 0.0, 0.0}, vw, vh);
    // Desplazar 9 píxeles en X y 6 en Y (hypot = 10.8 px <= 14 px) respecto al primer vértice (0,0,0)
    const int sx_snap = static_cast<int>(std::round(scr_v0.x + 9.0));
    const int sy_snap = static_cast<int>(std::round(scr_v0.y + 6.0));
    app.update_viewport_cursor(sx_snap, sy_snap, vw, vh);
    P23_ASSERT(app.drawing_state().snapped_to_first_polygon_vertex);
    P23_ASSERT((app.drawing_state().current_cursor_world - core::Vec3d{0.0, 0.0, 0.0}).norm() < 1e-6);

    // Clic izquierdo dentro del radio de 14 px debe cerrar el paño inmediatamente y pasar a selección de dirección
    app.handle_viewport_left_click(sx_snap, sy_snap, vw, vh);
    P23_ASSERT(app.obra().estructura().panyos.size() == 1);
    P23_ASSERT(app.drawing_state().awaiting_panyo_dir_reparto);
    const std::uint32_t p1_id = app.drawing_state().pending_panyo_id;
    P23_ASSERT(p1_id == app.obra().estructura().panyos.front().id);

    // Orientar dirección de reparto haciendo clic cerca de la arista vertical derecha (x=12, y=4 -> paralela a Y)
    const core::Vec3d scr_right_edge = av->camera.project_to_screen({12.0, 4.0, 0.0}, vw, vh);
    app.handle_viewport_left_click(
        static_cast<int>(std::round(scr_right_edge.x)),
        static_cast<int>(std::round(scr_right_edge.y)), vw, vh);
    P23_ASSERT(!app.drawing_state().awaiting_panyo_dir_reparto);
    const auto* p1 = app.obra().find_panyo(p1_id);
    P23_ASSERT(p1 != nullptr);
    P23_ASSERT(std::abs(p1->direccion_reparto.x) < 1e-4);
    P23_ASSERT(std::abs(std::abs(p1->direccion_reparto.y) - 1.0) < 1e-4);

    // 1B. Cierre inmediato mediante Doble Clic (`WM_LBUTTONDBLCLK` -> `handle_viewport_double_click`)
    app.apply_exact_coordinate_expression("15, 0, 0");
    app.apply_exact_coordinate_expression("21, 0, 0");
    app.apply_exact_coordinate_expression("18, 6, 0");
    P23_ASSERT(app.drawing_state().polygon_vertices.size() == 3);
    const core::Vec3d scr_tri = av->camera.project_to_screen({18.0, 6.0, 0.0}, vw, vh);
    P23_ASSERT(app.handle_viewport_double_click(
        static_cast<int>(std::round(scr_tri.x)),
        static_cast<int>(std::round(scr_tri.y)), vw, vh));
    P23_ASSERT(app.obra().estructura().panyos.size() == 2);
    // Confirmar dirección por defecto con Enter global (`handle_global_enter_key`)
    P23_ASSERT(app.drawing_state().awaiting_panyo_dir_reparto);
    P23_ASSERT(app.handle_global_enter_key());
    P23_ASSERT(!app.drawing_state().awaiting_panyo_dir_reparto);

    // 1C. Cierre inmediato mediante Enter global (`handle_global_enter_key`) en `Lamina_Nueva`
    app.execute_command("Lamina_Nueva");
    app.apply_exact_coordinate_expression("0, 12, 0");
    app.apply_exact_coordinate_expression("6, 12, 0");
    app.apply_exact_coordinate_expression("6, 17, 0");
    app.apply_exact_coordinate_expression("0, 17, 0");
    P23_ASSERT(app.drawing_state().polygon_vertices.size() == 4);
    P23_ASSERT(app.handle_global_enter_key());
    P23_ASSERT(app.obra().estructura().laminas.size() == 1);
    P23_ASSERT(app.drawing_state().polygon_vertices.empty());

    // 1D. Generación automática de paño detectando contorno cerrado de barras (`create_panyo_from_closed_bar_contour`)
    const auto n1 = app.obra_mut().add_nudo({-10.0, 0.0, 0.0});
    const auto n2 = app.obra_mut().add_nudo({-4.0,  0.0, 0.0});
    const auto n3 = app.obra_mut().add_nudo({-4.0,  5.0, 0.0});
    const auto n4 = app.obra_mut().add_nudo({-10.0, 5.0, 0.0});
    app.obra_mut().add_barra(n1, n2, "IPE 200", "S275");
    app.obra_mut().add_barra(n2, n3, "IPE 200", "S275");
    app.obra_mut().add_barra(n3, n4, "IPE 200", "S275");
    app.obra_mut().add_barra(n4, n1, "IPE 200", "S275");

    const std::uint32_t auto_pid = app.create_panyo_from_closed_bar_contour({-7.0, 2.5, 0.0});
    P23_ASSERT(auto_pid != 0);
    P23_ASSERT(app.obra().estructura().panyos.size() == 3);
    P23_ASSERT(app.obra().find_panyo(auto_pid)->vertices.size() == 4);
}

// -----------------------------------------------------------------------------
// 2. Equilibrio Estático Exacto (`verificar_equilibrio_estatico_reparto`) en Paños
//    Rectangulares, Triangulares, Trapezoidales, en L e Inclinados con los 6 Ámbitos y 4 Leyes Variables
// -----------------------------------------------------------------------------
void test_exact_panel_load_distribution_equilibrium() {
    using namespace cypeclon;
    using namespace cypeclon::model;

    // 2A. Paño rectangular 6x4 m — Banda Oblicua con variación transversal (`DosBordesBanda`)
    {
        Obra obra;
        const auto pid = build_framed_panel_obra(
            obra,
            {{0.0, 0.0, 0.0}, {6.0, 0.0, 0.0}, {6.0, 4.0, 0.0}, {0.0, 4.0, 0.0}},
            TipoRepartoPanyo::Unidireccional,
            {0.0, 1.0, 0.0});

        CargaSuperficialPanyo cs{};
        cs.panyo_id = pid;
        cs.hipotesis_id = 1;
        cs.ambito = AmbitoCargaSuperficial::BandaOblicua;
        cs.modo_ley_variable = ModoLeyVariableCargaSuperficial::DosBordesBanda;
        cs.es_variable = true;
        cs.valor_kn_m2 = 2.0;
        cs.valor_q2_kn_m2 = 6.0;
        cs.punto_banda_a = {0.5, 0.5, 0.0};
        cs.punto_banda_b = {5.5, 3.5, 0.0};
        cs.ancho_banda_izq_m = 0.80;
        cs.ancho_banda_der_m = 0.60;
        cs.variar_transversal_banda = true;
        cs.direccion = {0.0, 0.0, -1.0};
        obra.add_carga_superficial_panyo_completa(cs);

        const auto* pan = obra.find_panyo(pid);
        const auto eq = PanelLoadDistributionEngine::verificar_equilibrio_estatico_reparto(
            *pan, obra.estructura().cargas_superficiales, obra.estructura().cargas_lineales,
            obra.estructura().barras, obra.estructura().nudos);
        P23_ASSERT(eq.en_equilibrio);
        P23_ASSERT(std::abs(eq.resultante_superficial_kn.z) > 5.0);
        P23_ASSERT(eq.error_fuerza_kn < 1e-3);
        P23_ASSERT(eq.error_momento_knm < 1e-2);
    }

    // 2B. Paño Triangular + Trapezoidal con ley lineal `LinealCoeficientes` y `TresPuntos`
    {
        Obra obra;
        const auto pid_tri = build_framed_panel_obra(
            obra,
            {{0.0, 0.0, 0.0}, {5.0, 0.0, 0.0}, {2.0, 4.0, 0.0}},
            TipoRepartoPanyo::Unidireccional,
            {1.0, 0.0, 0.0});

        CargaSuperficialPanyo cs_tri{};
        cs_tri.panyo_id = pid_tri;
        cs_tri.hipotesis_id = 1;
        cs_tri.ambito = AmbitoCargaSuperficial::TodoElPanyo;
        cs_tri.modo_ley_variable = ModoLeyVariableCargaSuperficial::TresPuntos;
        cs_tri.es_variable = true;
        cs_tri.valor_kn_m2 = 1.5;
        cs_tri.valor_q2_kn_m2 = 4.5;
        cs_tri.valor_q3_kn_m2 = 3.0;
        cs_tri.direccion = {0.0, 0.0, -1.0};
        obra.add_carga_superficial_panyo_completa(cs_tri);

        const auto eq_tri = PanelLoadDistributionEngine::verificar_equilibrio_estatico_reparto(
            *obra.find_panyo(pid_tri), obra.estructura().cargas_superficiales, obra.estructura().cargas_lineales,
            obra.estructura().barras, obra.estructura().nudos);
        P23_ASSERT(eq_tri.en_equilibrio);

        const auto pid_trap = build_framed_panel_obra(
            obra,
            {{8.0, 0.0, 0.0}, {15.0, 0.0, 0.0}, {13.5, 4.5, 0.0}, {9.0, 4.5, 0.0}},
            TipoRepartoPanyo::BidireccionalIsotropo,
            {0.0, 1.0, 0.0});

        CargaSuperficialPanyo cs_trap{};
        cs_trap.panyo_id = pid_trap;
        cs_trap.hipotesis_id = 1;
        cs_trap.ambito = AmbitoCargaSuperficial::PoligonalEnZona;
        cs_trap.poligono_zona = {{9.0, 0.5, 0.0}, {14.0, 0.5, 0.0}, {13.0, 3.8, 0.0}, {9.5, 3.8, 0.0}};
        cs_trap.modo_ley_variable = ModoLeyVariableCargaSuperficial::LinealCoeficientes;
        cs_trap.es_variable = true;
        cs_trap.valor_kn_m2 = 2.0;
        cs_trap.coef_lineal_a = 0.25;
        cs_trap.coef_lineal_b = 0.40;
        cs_trap.ley_en_coordenadas_globales_xy = true;
        cs_trap.direccion = {0.0, 0.0, -1.0};
        obra.add_carga_superficial_panyo_completa(cs_trap);

        const auto eq_trap = PanelLoadDistributionEngine::verificar_equilibrio_estatico_reparto(
            *obra.find_panyo(pid_trap), obra.estructura().cargas_superficiales, obra.estructura().cargas_lineales,
            obra.estructura().barras, obra.estructura().nudos);
        P23_ASSERT(eq_trap.en_equilibrio);
    }

    // 2C. Paño no convexo en L (6 vértices) + Faldón de cubierta inclinado en 3D con carga local normal
    {
        Obra obra;
        const auto pid_l = build_framed_panel_obra(
            obra,
            {{0.0, 0.0, 0.0}, {6.0, 0.0, 0.0}, {6.0, 3.0, 0.0},
             {3.0, 3.0, 0.0}, {3.0, 6.0, 0.0}, {0.0, 6.0, 0.0}},
            TipoRepartoPanyo::Unidireccional,
            {0.0, 1.0, 0.0});
        // Barra interior divisoria para recoger el escalón entrante de la L
        const auto n_int_a = obra.add_nudo({0.0, 3.0, 0.0}, VinculacionExterior::Empotrado);
        obra.add_barra(n_int_a, 4, "IPE 240", "S275");

        obra.add_carga_superficial_panyo(pid_l, 1, 4.0, {0.0, 0.0, -1.0}, false, "SC Uso L");
        obra.actualizar_reparto_cargas_panyos_a_barras();
        const auto eq_l = PanelLoadDistributionEngine::verificar_equilibrio_estatico_reparto(
            *obra.find_panyo(pid_l), obra.estructura().cargas_superficiales, obra.estructura().cargas_lineales,
            obra.estructura().barras, obra.estructura().nudos);
        P23_ASSERT(eq_l.en_equilibrio);
        // Área de la L = 6*3 + 3*3 = 27 m2 -> Fz = -108 kN
        P23_ASSERT(std::abs(eq_l.resultante_superficial_kn.z - (-108.0)) < 1e-3);

        // Faldón inclinado 3D (z sube de 4.0 m a 6.5 m) con presión en ejes locales del paño
        const auto pid_roof = build_framed_panel_obra(
            obra,
            {{10.0, 0.0, 4.0}, {16.0, 0.0, 6.5}, {16.0, 5.0, 6.5}, {10.0, 5.0, 4.0}},
            TipoRepartoPanyo::Unidireccional,
            {1.0, 0.0, 2.5 / 6.0});
        CargaSuperficialPanyo cs_roof{};
        cs_roof.panyo_id = pid_roof;
        cs_roof.hipotesis_id = 1;
        cs_roof.ambito = AmbitoCargaSuperficial::ZonaRectangularLocal;
        cs_roof.tiene_limites_zona_locales = true;
        cs_roof.u_min_zona_m = 0.5;
        cs_roof.u_max_zona_m = 5.5;
        cs_roof.v_min_zona_m = 0.5;
        cs_roof.v_max_zona_m = 4.5;
        cs_roof.valor_kn_m2 = 1.20;
        cs_roof.en_ejes_locales_panyo = true;
        cs_roof.sistema_ejes = SistemaEjesCarga::LocalesElemento;
        cs_roof.direccion = {0.0, 0.0, -1.0};
        obra.add_carga_superficial_panyo_completa(cs_roof);

        const auto eq_roof = PanelLoadDistributionEngine::verificar_equilibrio_estatico_reparto(
            *obra.find_panyo(pid_roof), obra.estructura().cargas_superficiales, obra.estructura().cargas_lineales,
            obra.estructura().barras, obra.estructura().nudos);
        P23_ASSERT(eq_roof.en_equilibrio);
    }
}

// -----------------------------------------------------------------------------
// 3. Exclusión Selectiva de Barras Interiores (`activar_desactivar_cargas_superf_barra`)
// -----------------------------------------------------------------------------
void test_selective_bar_exclusion_and_visual_markers() {
    using namespace cypeclon;
    using namespace cypeclon::model;

    gui::AppWindow app;
    init_empty_app(app, "Obra_Excl_Barras");
    auto& obra = app.obra_mut();

    const auto pid = build_framed_panel_obra(
        obra,
        {{0.0, 0.0, 0.0}, {6.0, 0.0, 0.0}, {6.0, 4.0, 0.0}, {0.0, 4.0, 0.0}},
        TipoRepartoPanyo::Unidireccional,
        {0.0, 1.0, 0.0});
    // Añadir diagonal interior de arriostramiento entre nudos 1 (0,0,0) y 3 (6,4,0)
    const auto diag_bar_id = obra.add_barra(1, 3, "R 16", "S275");
    obra.add_carga_superficial_panyo(pid, 1, 3.0, {0.0, 0.0, -1.0}, false, "Sobrecarga Cubierta");
    obra.actualizar_reparto_cargas_panyos_a_barras();

    // Antes de excluir la diagonal, la diagonal recibe carga por estar coplanar dentro del paño
    bool diag_had_load = false;
    for (const auto& cl : obra.estructura().cargas_lineales) {
        if (cl.barra_id == diag_bar_id && cl.generada_por_panyo) {
            diag_had_load = true;
        }
    }
    P23_ASSERT(diag_had_load);

    // Excluir la barra diagonal mediante el comando interactivo `activar_desactivar_cargas_superf_barra`
    app.execute_command("activar_desactivar_cargas_superf_barra");
    app.apply_exact_coordinate_expression("3.0, 2.0, 0.0"); // Punto medio de la diagonal

    const auto* pan = obra.find_panyo(pid);
    P23_ASSERT(pan != nullptr);
    P23_ASSERT(!pan->barras_excluidas_reparto.empty());
    P23_ASSERT(pan->barras_excluidas_reparto.front() == diag_bar_id);

    // Verificar que la diagonal ya NO recibe ninguna carga generada por paño y que el 100% de los 72 kN va a las vigas activas
    for (const auto& cl : obra.estructura().cargas_lineales) {
        if (cl.generada_por_panyo) {
            P23_ASSERT(cl.barra_id != diag_bar_id);
        }
    }
    const auto eq = PanelLoadDistributionEngine::verificar_equilibrio_estatico_reparto(
        *pan, obra.estructura().cargas_superficiales, obra.estructura().cargas_lineales,
        obra.estructura().barras, obra.estructura().nudos);
    P23_ASSERT(eq.en_equilibrio);
    P23_ASSERT(std::abs(eq.resultante_barras_kn.z - (-72.0)) < 1e-3);

    // Verificar marcadores visuales 3D en `SceneTessellator` para barras excluidas
    const auto* av = app.mdi_manager().active_view();
    const auto tess = app.scene_tessellator().build_scene(
        obra, av->camera, 1280, 800, cad::RenderRepresentationMode::AlambricoUnifilar,
        app.build_category_filter(), false, true, nullptr, false);
    P23_ASSERT(!tess.excluded_tributary_bar_segments.empty());
    P23_ASSERT(!tess.panyo_surface_triangles.empty());
    P23_ASSERT(!tess.panyo_direction_segments.empty());
}

// -----------------------------------------------------------------------------
// 4. Edición Interactiva de Paños (`mover_panyo`, `dividir_panyo`, `copiar_superficies_carga`,
//    `mover_superficie_carga`, `editar_panyo`) y Persistencia Binaria `.ed3` + JSON
// -----------------------------------------------------------------------------
void test_panel_editing_commands_and_serialization() {
    using namespace cypeclon;
    using namespace cypeclon::model;

    gui::AppWindow app;
    init_empty_app(app, "Obra_Edit_Panyo");
    auto& obra = app.obra_mut();

    const auto pid1 = build_framed_panel_obra(
        obra,
        {{0.0, 0.0, 0.0}, {6.0, 0.0, 0.0}, {6.0, 4.0, 0.0}, {0.0, 4.0, 0.0}},
        TipoRepartoPanyo::Unidireccional,
        {0.0, 1.0, 0.0});
    const auto pid2 = build_framed_panel_obra(
        obra,
        {{8.0, 0.0, 0.0}, {14.0, 0.0, 0.0}, {14.0, 4.0, 0.0}, {8.0, 4.0, 0.0}},
        TipoRepartoPanyo::BidireccionalIsotropo,
        {1.0, 0.0, 0.0});

    CargaSuperficialPanyo cs{};
    cs.panyo_id = pid1;
    cs.hipotesis_id = 1;
    cs.ambito = AmbitoCargaSuperficial::BandaOblicua;
    cs.punto_banda_a = {1.0, 1.0, 0.0};
    cs.punto_banda_b = {5.0, 3.0, 0.0};
    cs.ancho_banda_izq_m = 0.75;
    cs.ancho_banda_der_m = 0.55;
    cs.valor_kn_m2 = 3.5;
    cs.direccion = {0.0, 0.0, -1.0};
    obra.add_carga_superficial_panyo_completa(cs);

    // Copiar superficies de carga de pid1 a pid2 mediante receptor `copiar_superficies_carga`
    app.execute_command("copiar_superficies_carga");
    app.apply_exact_coordinate_expression("3.0, 2.0, 0.0");  // Origen: pid1
    app.apply_exact_coordinate_expression("11.0, 2.0, 0.0"); // Destino: pid2
    std::size_t count_pid2_loads = 0;
    for (const auto& c : obra.estructura().cargas_superficiales) {
        if (c.panyo_id == pid2) ++count_pid2_loads;
    }
    P23_ASSERT(count_pid2_loads == 1);

    // Mover superficie de carga en pid2 mediante receptor `mover_superficie_carga`
    app.execute_command("mover_superficie_carga");
    app.apply_exact_coordinate_expression("11.0, 2.0, 0.0");
    app.apply_exact_coordinate_expression("11.5, 2.25, 0.0");

    // Editar propiedades del paño con `DialogoCargaSuperficialPanyo` (`editar_panyo`)
    app.execute_command("editar_panyo");
    app.open_panyo_dialog_for_active_receptor(pid1);
    P23_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::CargaSuperficialPanyo);
    app.dlg_carga_superficial_panyo().set_referencia_panyo("Forjado Cubierta P1");
    app.dlg_carga_superficial_panyo().seleccionar_direccion_reparto_por_arista(obra, 0);
    P23_ASSERT(app.confirm_carga_superficial_panyo_dialog());
    P23_ASSERT(obra.find_panyo(pid1)->referencia == "Forjado Cubierta P1");

    // Dividir paño pid1 en dos subpaños triangulares entre vértices 0 y 2 (`dividir_panyo`) + viga diagonal
    obra.add_barra(1, 3, "IPE 240", "S275");
    const auto split_ids = obra.dividir_panyo(pid1, 0, 2);
    P23_ASSERT(split_ids.first != 0 && split_ids.second != 0);
    P23_ASSERT(obra.estructura().panyos.size() == 3);

    // Persistencia completa Binaria `.ed3` y JSON sin pérdida
    io::BinaryWriter writer({2027, 1, 0});
    obra.write_binary(writer);
    io::BinaryReader reader(writer.take_buffer());
    Obra obra_from_bin;
    P23_ASSERT(obra_from_bin.read_binary(reader));
    P23_ASSERT(obra_from_bin.estructura().panyos.size() == obra.estructura().panyos.size());
    P23_ASSERT(obra_from_bin.estructura().cargas_superficiales.size() == obra.estructura().cargas_superficiales.size());
    P23_ASSERT(obra_from_bin.estructura().cargas_superficiales.front().ambito == AmbitoCargaSuperficial::BandaOblicua);
    P23_ASSERT(std::abs(obra_from_bin.estructura().cargas_superficiales.front().ancho_banda_izq_m - 0.75) < 1e-6);

    const io::JsonValue jdoc = obra.to_json();
    const auto jparsed = io::JsonValue::parse(jdoc.dump(2));
    P23_ASSERT(jparsed.has_value());
    Obra obra_from_json;
    P23_ASSERT(obra_from_json.from_json(*jparsed));
    P23_ASSERT(obra_from_json.estructura().panyos.size() == obra.estructura().panyos.size());
    P23_ASSERT(obra_from_json.estructura().cargas_superficiales.size() == obra.estructura().cargas_superficiales.size());
    P23_ASSERT(obra_from_json.estructura().cargas_superficiales.front().ambito == AmbitoCargaSuperficial::BandaOblicua);
}

// -----------------------------------------------------------------------------
// 5. Visualización 3D de Prismas Extruidos de Cargas + Solver MEF de Subpolígonos y Aristas en `Lamina3d`
// -----------------------------------------------------------------------------
void test_3d_load_prisms_and_shell_subpolygon_edge_solver() {
    using namespace cypeclon;
    using namespace cypeclon::model;

    gui::AppWindow app;
    init_empty_app(app, "Obra_Vis3D_ShellLoads");
    auto& obra = app.obra_mut();

    // Crear lámina MEF de hormigón 4x4 m apoyada en sus 4 esquinas
    obra.add_nudo({0.0, 0.0, 0.0}, VinculacionExterior::Empotrado);
    obra.add_nudo({4.0, 0.0, 0.0}, VinculacionExterior::Empotrado);
    obra.add_nudo({4.0, 4.0, 0.0}, VinculacionExterior::Empotrado);
    obra.add_nudo({0.0, 4.0, 0.0}, VinculacionExterior::Empotrado);

    const auto lid = obra.add_lamina(
        {{0.0, 0.0, 0.0}, {4.0, 0.0, 0.0}, {4.0, 4.0, 0.0}, {0.0, 4.0, 0.0}},
        0.20, "C25/30");
    if (auto* lam = obra.find_lamina_mut(lid)) {
        lam->tamano_discretizacion_m = 1.0; // Malla 4x4 para coincidir exactamente con el subpolígono [1..3]x[1..3]
    }
    obra.discretizar_todas_las_laminas(1.0);

    // Crear hipótesis dedicada Q_SUB para aislar las cargas parciales de lámina sin peso propio
    const auto hip_q = obra.add_hipotesis_carga("QSUB", "Sobrecarga parcial en lámina", 2);

    // 5A. Carga superficial en subpolígono interior 2x2 m (Área = 4 m², q = 5 kN/m² -> Fz = -20 kN)
    CargaLamina3d cl_sub{};
    cl_sub.lamina_id = lid;
    cl_sub.hipotesis_id = hip_q;
    cl_sub.tipo = TipoCargaLamina::SuperficialSubpoligono;
    cl_sub.valor_kn_m2_o_kn = 5.0;
    cl_sub.direccion = {0.0, 0.0, -1.0};
    cl_sub.subpoligono = {{1.0, 1.0, 0.0}, {3.0, 1.0, 0.0}, {3.0, 3.0, 0.0}, {1.0, 3.0, 0.0}};
    obra.add_carga_lamina(cl_sub);

    // 5B. Carga lineal en la arista inferior y=0 (longitud = 4 m, q = 2.5 kN/m -> Fz = -10 kN)
    CargaLamina3d cl_edge{};
    cl_edge.lamina_id = lid;
    cl_edge.hipotesis_id = hip_q;
    cl_edge.tipo = TipoCargaLamina::LinealEnArista;
    cl_edge.subpoligono = {{0.0, 0.0, 0.0}, {4.0, 0.0, 0.0}};
    cl_edge.valor_kn_m2_o_kn = 2.5;
    cl_edge.direccion = {0.0, 0.0, -1.0};
    obra.add_carga_lamina(cl_edge);

    // Verificar escena 3D de prismas, flechas y etiquetas proyectadas por hipótesis activa
    obra.estructura_mut().config_vis_cargas.hipotesis_activa_vista_id = hip_q;
    obra.estructura_mut().config_vis_cargas.mostrar_cargas_visibles = true;
    obra.estructura_mut().config_vis_cargas.mostrar_valores_numericos = true;

    const auto loads_3d = app.build_active_loads_3d_scene();
    P23_ASSERT(!loads_3d.prism_triangles.empty());
    P23_ASSERT(!loads_3d.prism_wire_segments.empty());
    P23_ASSERT(!loads_3d.arrow_segments.empty());
    P23_ASSERT(loads_3d.labels_3d.size() >= 2);

    const auto proj_labels = app.build_projected_viewport_labels(1280, 800);
    P23_ASSERT(!proj_labels.empty());

    // Resolver caso de carga QSUB y comprobar equilibrio global de reacciones Rz = +30 kN (20 kN subpolígono + 10 kN arista)
    const auto res_q = solver::SolverEngine::resolver_caso_carga(obra, {{hip_q, 1.0}}, hip_q, "QSUB", "Sobrecarga parcial");
    P23_ASSERT(!res_q.reacciones_apoyos.empty());

    double sum_rz_kn = 0.0;
    for (const auto& rx : res_q.reacciones_apoyos) {
        sum_rz_kn += rx.fz_kn;
    }
    P23_ASSERT(std::abs(sum_rz_kn - 30.0) < 0.25);
}

// -----------------------------------------------------------------------------
// 6. Fase 23 (A-065): Efecto Topográfico / Orográfico Direccional (`vientoorog.dll`)
//    y Factor Dinámico Estructural (`compviento.dll`) en Normativas Internacionales
// -----------------------------------------------------------------------------
void test_directional_orography_and_international_wind_standards() {
    using namespace cypeclon::codes;

    PerfilOrograficoDireccional colina_cresta{};
    colina_cresta.tipo = TipoOrografiaTerreno::ColinaLoma2D;
    colina_cresta.altura_cresta_h_m = 20.0;
    colina_cresta.longitud_barlovento_lu_m = 60.0; // Φ = 0.333 >= 0.30
    colina_cresta.longitud_sotavento_ld_m = 80.0;
    colina_cresta.distancia_edificio_x_m = 0.0;    // En la cresta exacta

    // EC1 / CTE: c_o(z=5m) > 1.35 en la cresta de una colina escarpada, mientras terreno llano da 1.0
    const auto orog_ec1 = WindOrography3dEngine::calcular_factor_orografico(
        NormaVientoGlobal3d::EC1_EN1991_1_4_Generico,
        GradoAsperezaEntorno::GradoII_RuralLlano,
        colina_cresta, 5.0);
    P23_ASSERT(orog_ec1.co_velocidad > 1.30 && orog_ec1.co_velocidad < 1.70);
    P23_ASSERT(orog_ec1.kzt_presion > 1.69);

    // ASCE 7-22: K_zt = (1 + K1 * K2 * K3)^2 > 1.50 en la cresta y decae con la altura z
    const auto orog_asce_low = WindOrography3dEngine::calcular_factor_orografico(
        NormaVientoGlobal3d::ASCE_7_22_USA,
        GradoAsperezaEntorno::GradoII_RuralLlano,
        colina_cresta, 4.0);
    const auto orog_asce_high = WindOrography3dEngine::calcular_factor_orografico(
        NormaVientoGlobal3d::ASCE_7_22_USA,
        GradoAsperezaEntorno::GradoII_RuralLlano,
        colina_cresta, 45.0);
    P23_ASSERT(orog_asce_low.kzt_presion > 1.50);
    P23_ASSERT(orog_asce_low.kzt_presion > orog_asce_high.kzt_presion);

    // ABNT NBR 6123 (S_1 > 1.0) e IS 875 India (1.0 < k_3 <= 1.36)
    const auto orog_nbr = WindOrography3dEngine::calcular_factor_orografico(
        NormaVientoGlobal3d::ABNT_NBR_6123_2023,
        GradoAsperezaEntorno::GradoII_RuralLlano,
        colina_cresta, 6.0);
    P23_ASSERT(orog_nbr.co_velocidad > 1.15);

    const auto orog_ind = WindOrography3dEngine::calcular_factor_orografico(
        NormaVientoGlobal3d::IS_875_2015_India,
        GradoAsperezaEntorno::GradoII_RuralLlano,
        colina_cresta, 6.0);
    P23_ASSERT(orog_ind.co_velocidad > 1.10 && orog_ind.co_velocidad <= 1.361);

    // Asimetría direccional: rumbo +X con escarpadura ascendente vs rumbo -X con terreno llano
    ConfiguracionVientoGlobal3d cfg{};
    cfg.norma = NormaVientoGlobal3d::CTE_DB_SE_AE_Espana;
    cfg.velocidad_basica_vb_m_s = 29.0;
    cfg.orografia_por_rumbo[static_cast<std::size_t>(RumboVientoCardinal::MasX_0deg)] = colina_cresta;
    cfg.orografia_por_rumbo[static_cast<std::size_t>(RumboVientoCardinal::MenosX_180deg)].tipo =
        TipoOrografiaTerreno::TerrenoLlano;

    const auto qp_pos_x = WindOrography3dEngine::evaluar_presion_punta_z(cfg, RumboVientoCardinal::MasX_0deg, 10.0);
    const auto qp_neg_x = WindOrography3dEngine::evaluar_presion_punta_z(cfg, RumboVientoCardinal::MenosX_180deg, 10.0);
    P23_ASSERT(qp_pos_x.qp_punta_kn_m2 > qp_neg_x.qp_punta_kn_m2 * 1.40);

    // Factor dinámico estructural c_s*c_d en edificio esbelto metálico de H = 55 m vs nave baja de H = 8 m
    const double cscd_bajo = WindOrography3dEngine::calcular_factor_dinamico_estructural(
        cfg, RumboVientoCardinal::MasX_0deg, 20.0, 30.0, 8.0);
    const double cscd_esbelto = WindOrography3dEngine::calcular_factor_dinamico_estructural(
        cfg, RumboVientoCardinal::MasX_0deg, 16.0, 16.0, 55.0);
    P23_ASSERT(std::abs(cscd_bajo - 1.0) < 1e-6);
    P23_ASSERT(cscd_esbelto > 0.85 && cscd_esbelto <= 1.35);
}

// -----------------------------------------------------------------------------
// 7. Fase 23 (A-065): Generación Global de Cargas de Viento 3D Zonificadas (A–E y F–J)
//    sobre Paños y Láminas Arbitrarias, Marquesinas y Plantas con Excentricidad (`veviento.dll`)
// -----------------------------------------------------------------------------
void test_global_3d_wind_zoning_panels_shells_and_dialog() {
    using namespace cypeclon;
    using namespace cypeclon::model;
    using namespace cypeclon::codes;

    gui::AppWindow app;
    init_empty_app(app, "Obra_Viento3D_Global");
    auto& obra = app.obra_mut();

    // Construir nave/edificio 3D libre de 12 x 18 m, aleros a Z = 6 m y cumbrera a Z = 8 m
    const auto n1 = obra.add_nudo({0.0,  0.0, 0.0}, VinculacionExterior::Empotrado);
    const auto n2 = obra.add_nudo({12.0, 0.0, 0.0}, VinculacionExterior::Empotrado);
    const auto n3 = obra.add_nudo({12.0, 18.0, 0.0}, VinculacionExterior::Empotrado);
    const auto n4 = obra.add_nudo({0.0,  18.0, 0.0}, VinculacionExterior::Empotrado);

    const auto n5 = obra.add_nudo({0.0,  0.0, 6.0});
    const auto n6 = obra.add_nudo({12.0, 0.0, 6.0});
    const auto n7 = obra.add_nudo({12.0, 18.0, 6.0});
    const auto n8 = obra.add_nudo({0.0,  18.0, 6.0});

    const auto n9  = obra.add_nudo({6.0, 0.0,  8.0});
    const auto n10 = obra.add_nudo({6.0, 18.0, 8.0});

    // Pilares, vigas de alero, dinteles y cumbrera
    obra.add_barra(n1, n5, "HEB 240", "S275");
    obra.add_barra(n2, n6, "HEB 240", "S275");
    obra.add_barra(n3, n7, "HEB 240", "S275");
    obra.add_barra(n4, n8, "HEB 240", "S275");
    obra.add_barra(n5, n8, "IPE 240", "S275");
    obra.add_barra(n6, n7, "IPE 240", "S275");
    obra.add_barra(n5, n9, "IPE 300", "S275");
    obra.add_barra(n9, n6, "IPE 300", "S275");
    obra.add_barra(n8, n10, "IPE 300", "S275");
    obra.add_barra(n10, n7, "IPE 300", "S275");
    obra.add_barra(n9, n10, "IPE 220", "S275");
    obra.add_barra(n1, n4, "IPE 200", "S275");
    obra.add_barra(n2, n3, "IPE 200", "S275");

    // Fachada izquierda (X = 0, área = 18 * 6 = 108 m²) y fachada derecha (X = 12) como Paños 3D
    const auto p_fach_izq = obra.add_panyo(
        {{0.0, 0.0, 0.0}, {0.0, 18.0, 0.0}, {0.0, 18.0, 6.0}, {0.0, 0.0, 6.0}},
        {0.0, 0.0, 1.0});
    const auto p_fach_der = obra.add_panyo(
        {{12.0, 0.0, 0.0}, {12.0, 18.0, 0.0}, {12.0, 18.0, 6.0}, {12.0, 0.0, 6.0}},
        {0.0, 0.0, 1.0});
    // Faldón izquierdo de cubierta como Paño 3D y faldón derecho como Lámina MEF 3D
    const auto p_cub_izq = obra.add_panyo(
        {{0.0, 0.0, 6.0}, {6.0, 0.0, 8.0}, {6.0, 18.0, 8.0}, {0.0, 18.0, 6.0}},
        {1.0, 0.0, 2.0 / 6.0});
    const auto l_cub_der = obra.add_lamina(
        {{6.0, 0.0, 8.0}, {12.0, 0.0, 6.0}, {12.0, 18.0, 6.0}, {6.0, 18.0, 8.0}},
        0.15, "C25/30");
    obra.discretizar_todas_las_laminas(3.0);
    obra.add_nivel_planta("Nivel Alero", 6.0, 6.0, 1);

    // Abrir el diálogo modal interactivo desde el comando del Ribbon `Carga_viento_global_3d`
    P23_ASSERT(app.execute_command("Carga_viento_global_3d"));
    P23_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::GeneradorViento3dYOrografia);

    auto& dlg_w = app.dlg_generador_viento_3d();
    dlg_w.config_mut().modo_cerramiento = ModoCerramientoViento3d::EdificioConHuecos_MasMenosCpi;
    dlg_w.config_mut().generar_cargas_en_plantas = true;
    dlg_w.config_mut().incluir_excentricidad_planta = true;
    dlg_w.set_rumbo_seleccionado(RumboVientoCardinal::MasY_90deg);
    dlg_w.perfil_orografico_activo_mut().tipo = TipoOrografiaTerreno::EscarpaduraAscendente;
    dlg_w.perfil_orografico_activo_mut().altura_cresta_h_m = 16.0;
    dlg_w.perfil_orografico_activo_mut().longitud_barlovento_lu_m = 45.0;
    dlg_w.actualizar_previsualizacion(obra);

    // Verificar partición exacta de área: para rumbo +Y (+cpi), la fachada lateral p_fach_izq (108 m²)
    // se divide en Zonas A, B y C cuya suma de áreas debe coincidir al 100% con 108.0 m²!
    double area_fach_lat_vy = 0.0;
    int zonas_abc_count = 0;
    int zonas_fgh_count = 0;
    for (const auto& z : dlg_w.resumen_actual().zonas_generadas) {
        if (!z.es_lamina && z.entidad_id == p_fach_izq && z.codigo_hipotesis == "V+Y(+cpi)") {
            area_fach_lat_vy += z.area_zona_m2;
            ++zonas_abc_count;
        }
        if (!z.es_lamina && z.entidad_id == p_cub_izq && z.codigo_hipotesis == "V+X(+cpi)") {
            ++zonas_fgh_count;
        }
    }
    P23_ASSERT(zonas_abc_count >= 2);
    P23_ASSERT(std::abs(area_fach_lat_vy - 108.0) < 1e-3);
    P23_ASSERT(zonas_fgh_count >= 3); // Zonas F (2 esquinas), G (alero central) y H (interior faldón)

    // Confirmar el diálogo y verificar hipótesis incompatibles, cargas en paños/láminas/plantas e idempotencia
    P23_ASSERT(app.confirm_generador_viento_3d_y_orografia_dialog());
    const std::size_t n_hips_1 = obra.estructura().hipotesis.size();
    const std::size_t n_csup_1 = obra.estructura().cargas_superficiales.size();
    const std::size_t n_clam_1 = obra.estructura().cargas_laminas.size();
    P23_ASSERT(n_hips_1 >= 9); // PP + 8 subhipótesis (±cpi) + hipótesis de planta (±e)
    P23_ASSERT(n_csup_1 >= 20);
    P23_ASSERT(n_clam_1 >= 8);
    P23_ASSERT(!app.last_exported_payload().empty());

    // Verificar equilibrio estático exacto del reparto a barras de las zonas eólicas en los 3 paños
    for (std::uint32_t pid : {p_fach_izq, p_fach_der, p_cub_izq}) {
        const auto eq = PanelLoadDistributionEngine::verificar_equilibrio_estatico_reparto(
            *obra.find_panyo(pid),
            obra.estructura().cargas_superficiales,
            obra.estructura().cargas_lineales,
            obra.estructura().barras,
            obra.estructura().nudos);
        P23_ASSERT(eq.en_equilibrio);
    }

    // Re-aplicar debe reemplazar limpiamente sin duplicar hipótesis `[Viento3D]`
    P23_ASSERT(app.open_generador_viento_3d_y_orografia_dialog(2));
    P23_ASSERT(app.confirm_generador_viento_3d_y_orografia_dialog());
    P23_ASSERT(obra.estructura().hipotesis.size() == n_hips_1);
    P23_ASSERT(obra.estructura().cargas_superficiales.size() == n_csup_1);

    // Verificar que los prismas 3D de viento se generan en el visor OpenGL
    const auto wind_scene_3d = app.build_active_loads_3d_scene();
    P23_ASSERT(!wind_scene_3d.prism_triangles.empty());
    P23_ASSERT(!wind_scene_3d.arrow_segments.empty());
}

// -----------------------------------------------------------------------------
// 8. Fase 23 (A-066): Base Geográfica Municipal (`pobesp.dll`, `bpzonmap.dll`) y
//    Cálculos Normativos de Nieve, Manguito de Hielo y Lluvia (`ec1.dll`, `ctesebas.dll`, `asce.dll`)
// -----------------------------------------------------------------------------
void test_municipal_climatic_database_and_international_snow_ice_rain() {
    using namespace cypeclon;
    using namespace cypeclon::codes;

    // 1. Consulta municipal en España, Portugal, Francia, EE.UU. y Canadá
    const auto m_navacerrada = SnowIceMunicipal3dEngine::buscar_municipio(PaisMapaClimatico::Espana, "Navacerrada");
    const auto m_granada     = SnowIceMunicipal3dEngine::buscar_municipio(PaisMapaClimatico::Espana, "Granada");
    const auto m_laspalmas   = SnowIceMunicipal3dEngine::buscar_municipio(PaisMapaClimatico::Espana, "Las Palmas");
    const auto m_guarda      = SnowIceMunicipal3dEngine::buscar_municipio(PaisMapaClimatico::Portugal, "Guarda");
    const auto m_chamonix    = SnowIceMunicipal3dEngine::buscar_municipio(PaisMapaClimatico::Francia, "Chamonix");
    const auto m_denver      = SnowIceMunicipal3dEngine::buscar_municipio(PaisMapaClimatico::EEUU, "Denver");
    const auto m_montreal    = SnowIceMunicipal3dEngine::buscar_municipio(PaisMapaClimatico::Canada, "Montréal");

    P23_ASSERT(m_navacerrada.has_value() && m_navacerrada->altitud_m > 1150.0);
    P23_ASSERT(m_granada.has_value() && m_granada->aceleracion_sismica_ab_g >= 0.20);
    P23_ASSERT(m_laspalmas.has_value());
    P23_ASSERT(m_guarda.has_value() && m_chamonix.has_value() && m_denver.has_value() && m_montreal.has_value());

    model::Obra obra_test;
    ConfiguracionNieveHieloGlobal3d cfg_s{};
    ConfiguracionVientoGlobal3d cfg_v{};

    // Canarias nivel del mar -> sk = 0; Navacerrada (>1200 m, Zona 1) -> sk >= 2.2 kN/m²
    SnowIceMunicipal3dEngine::aplicar_municipio_a_configuracion(*m_laspalmas, cfg_s, &cfg_v, &obra_test);
    P23_ASSERT(SnowIceMunicipal3dEngine::calcular_sk_terreno_kn_m2(cfg_s) < 1e-6);

    SnowIceMunicipal3dEngine::aplicar_municipio_a_configuracion(*m_granada, cfg_s, &cfg_v, &obra_test);
    P23_ASSERT(std::abs(obra_test.datos_generales().aceleracion_sismica_basica_g - m_granada->aceleracion_sismica_ab_g) < 1e-6);

    SnowIceMunicipal3dEngine::aplicar_municipio_a_configuracion(*m_navacerrada, cfg_s, &cfg_v, &obra_test);
    const double sk_nava = SnowIceMunicipal3dEngine::calcular_sk_terreno_kn_m2(cfg_s);
    P23_ASSERT(sk_nava >= 2.25 && sk_nava < 3.50);
    P23_ASSERT(std::abs(cfg_v.velocidad_basica_vb_m_s - m_navacerrada->velocidad_viento_vb_m_s) < 1e-6);

    // Portugal (RSA/EC1-AN) y Francia (N84/EC1-AN)
    SnowIceMunicipal3dEngine::aplicar_municipio_a_configuracion(*m_guarda, cfg_s, &cfg_v, &obra_test);
    P23_ASSERT(SnowIceMunicipal3dEngine::calcular_sk_terreno_kn_m2(cfg_s) > 1.40);

    SnowIceMunicipal3dEngine::aplicar_municipio_a_configuracion(*m_chamonix, cfg_s, &cfg_v, &obra_test);
    P23_ASSERT(SnowIceMunicipal3dEngine::calcular_sk_terreno_kn_m2(cfg_s) > 3.00);

    // Coeficiente de forma μ_1 con y sin barreras retienenieve y limahoya μ_2
    cfg_s.norma = NormaNieveGlobal3d::CTE_DB_SE_AE_Espana;
    cfg_s.impedimento_deslizamiento_faldones = false;
    P23_ASSERT(std::abs(SnowIceMunicipal3dEngine::calcular_coeficiente_forma_mu1(cfg_s, 20.0) - 0.80) < 1e-6);
    P23_ASSERT(std::abs(SnowIceMunicipal3dEngine::calcular_coeficiente_forma_mu1(cfg_s, 45.0) - 0.40) < 1e-6);
    P23_ASSERT(SnowIceMunicipal3dEngine::calcular_coeficiente_forma_mu1(cfg_s, 65.0) < 1e-6);

    cfg_s.impedimento_deslizamiento_faldones = true;
    P23_ASSERT(std::abs(SnowIceMunicipal3dEngine::calcular_coeficiente_forma_mu1(cfg_s, 45.0) - 0.80) < 1e-6);
    P23_ASSERT(std::abs(SnowIceMunicipal3dEngine::calcular_coeficiente_limahoya_mu2(15.0) - 1.20) < 1e-6);
    P23_ASSERT(std::abs(SnowIceMunicipal3dEngine::calcular_coeficiente_limahoya_mu2(35.0) - 1.60) < 1e-6);

    // Manguito radial de hielo atmosférico crece con la altura Z y el canto del perfil
    cfg_s.espesor_radial_hielo_t0_mm = 15.0;
    model::Barra3d b_ipe{};
    b_ipe.id = 1;
    b_ipe.perfil = "IPE 300";
    const auto ice_low  = SnowIceMunicipal3dEngine::evaluar_manguito_hielo_barra(cfg_s, b_ipe, 5.0);
    const auto ice_high = SnowIceMunicipal3dEngine::evaluar_manguito_hielo_barra(cfg_s, b_ipe, 40.0);
    P23_ASSERT(ice_low.q_vertical_kn_m > 0.05);
    P23_ASSERT(ice_high.espesor_hielo_td_mm > ice_low.espesor_hielo_td_mm);
    P23_ASSERT(ice_high.q_vertical_kn_m > ice_low.q_vertical_kn_m);
}

// -----------------------------------------------------------------------------
// 9. Fase 23 (A-066): Detección 3D de Ventisqueros en Limahoyas, Saltos de Cubierta,
//    Petos, Aleros, Hielo y Lluvia sobre `Panyo3d` y `Lamina3d` + Equilibrio Estático
// -----------------------------------------------------------------------------
void test_global_3d_snow_drifts_valleys_stepdowns_ice_rain_and_dialog() {
    using namespace cypeclon;
    using namespace cypeclon::model;
    using namespace cypeclon::codes;

    gui::AppWindow app;
    init_empty_app(app, "Obra_Nieve3D_Ventisqueros");
    auto& obra = app.obra_mut();

    // Nave doble con LIMAhoya central en X = 8 m (Z_lima = 7.0 m, cumbreras en X=4 y X=12 a Z=8.5 m)
    // MÁS cuerpo anexo inferior plano en X ∈ [16, 24] a cota Z = 4.5 m (salto neto Δh = 2.5 m -> ls = 5.0 m)
    const auto n_l1 = obra.add_nudo({0.0,  0.0,  7.0}, VinculacionExterior::Empotrado);
    const auto n_l2 = obra.add_nudo({0.0,  12.0, 7.0}, VinculacionExterior::Empotrado);
    const auto n_r1 = obra.add_nudo({4.0,  0.0,  8.5}, VinculacionExterior::Empotrado);
    const auto n_r2 = obra.add_nudo({4.0,  12.0, 8.5}, VinculacionExterior::Empotrado);
    const auto n_v1 = obra.add_nudo({8.0,  0.0,  7.0}, VinculacionExterior::Empotrado);
    const auto n_v2 = obra.add_nudo({8.0,  12.0, 7.0}, VinculacionExterior::Empotrado);
    const auto n_r3 = obra.add_nudo({12.0, 0.0,  8.5}, VinculacionExterior::Empotrado);
    const auto n_r4 = obra.add_nudo({12.0, 12.0, 8.5}, VinculacionExterior::Empotrado);
    const auto n_e1 = obra.add_nudo({16.0, 0.0,  7.0}, VinculacionExterior::Empotrado);
    const auto n_e2 = obra.add_nudo({16.0, 12.0, 7.0}, VinculacionExterior::Empotrado);

    // Nudos del anexo bajo (Z = 4.5 m, X ∈ [16, 24])
    const auto n_a1 = obra.add_nudo({16.0, 0.0,  4.5}, VinculacionExterior::Empotrado);
    const auto n_a2 = obra.add_nudo({24.0, 0.0,  4.5}, VinculacionExterior::Empotrado);
    const auto n_a3 = obra.add_nudo({24.0, 12.0, 4.5}, VinculacionExterior::Empotrado);
    const auto n_a4 = obra.add_nudo({16.0, 12.0, 4.5}, VinculacionExterior::Empotrado);

    // Barras de contorno de los faldones de limahoya y del anexo bajo
    obra.add_barra(n_r1, n_r2, "IPE 240", "S275");
    obra.add_barra(n_v1, n_v2, "IPE 300", "S275");
    obra.add_barra(n_r3, n_r4, "IPE 240", "S275");
    obra.add_barra(n_r1, n_v1, "IPE 270", "S275");
    obra.add_barra(n_r2, n_v2, "IPE 270", "S275");
    obra.add_barra(n_v1, n_r3, "IPE 270", "S275");
    obra.add_barra(n_v2, n_r4, "IPE 270", "S275");
    obra.add_barra(n_r3, n_e1, "IPE 270", "S275");
    obra.add_barra(n_r4, n_e2, "IPE 270", "S275");
    obra.add_barra(n_e1, n_e2, "IPE 220", "S275");
    obra.add_barra(n_l1, n_l2, "IPE 220", "S275");
    obra.add_barra(n_l1, n_r1, "IPE 270", "S275");
    obra.add_barra(n_l2, n_r2, "IPE 270", "S275");

    obra.add_barra(n_a1, n_a2, "IPE 240", "S275");
    obra.add_barra(n_a2, n_a3, "IPE 240", "S275");
    obra.add_barra(n_a3, n_a4, "IPE 240", "S275");
    obra.add_barra(n_a4, n_a1, "IPE 240", "S275");

    // Dos paños convergiendo hacia la limahoya X = 8 m + paño exterior X ∈ [12, 16] + paño anexo bajo X ∈ [16, 24] + lámina MEF
    const auto p_lima_izq = obra.add_panyo(
        {{4.0, 0.0, 8.5}, {8.0, 0.0, 7.0}, {8.0, 12.0, 7.0}, {4.0, 12.0, 8.5}},
        {4.0, 0.0, -1.5});
    const auto p_lima_der = obra.add_panyo(
        {{8.0, 0.0, 7.0}, {12.0, 0.0, 8.5}, {12.0, 12.0, 8.5}, {8.0, 12.0, 7.0}},
        {4.0, 0.0, 1.5});
    const auto p_faldon_ext = obra.add_panyo(
        {{12.0, 0.0, 8.5}, {16.0, 0.0, 7.0}, {16.0, 12.0, 7.0}, {12.0, 12.0, 8.5}},
        {4.0, 0.0, -1.5});
    const auto p_anexo_bajo = obra.add_panyo(
        {{16.0, 0.0, 4.5}, {24.0, 0.0, 4.5}, {24.0, 12.0, 4.5}, {16.0, 12.0, 4.5}},
        {1.0, 0.0, 0.0});
    const auto l_faldon_izq = obra.add_lamina(
        {{0.0, 0.0, 7.0}, {4.0, 0.0, 8.5}, {4.0, 12.0, 8.5}, {0.0, 12.0, 7.0}},
        0.14, "C25/30");
    (void)l_faldon_izq;

    // Abrir el asistente desde el comando del Ribbon `Carga_nieve_global_3d`
    P23_ASSERT(app.execute_command("Carga_nieve_global_3d"));
    P23_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::GeneradorNieveHieloMunicipio3d);

    auto& dlg_s = app.dlg_generador_nieve_hielo_municipio_3d();
    P23_ASSERT(dlg_s.seleccionar_municipio_por_nombre("Navacerrada", obra, &app.dlg_generador_viento_3d().config_mut()));
    dlg_s.config_mut().generar_hielo_atmosferico_barras = true;
    dlg_s.config_mut().generar_sobrecarga_lluvia = true;
    dlg_s.config_mut().incluir_nieve_colgante_aleros = true;
    dlg_s.actualizar_previsualizacion(obra);

    // Debe haber detectado automáticamente la limahoya en X=8 y el salto de cubierta hacia el anexo bajo en X=16
    P23_ASSERT(dlg_s.resumen_actual().limahoyas_detectadas >= 1);
    P23_ASSERT(dlg_s.resumen_actual().saltos_cubierta_detectados >= 1);

    // Verificar que en `p_anexo_bajo` el ventisquero `Salto-Cota` tiene ley trapecial decreciente (q_inicio > q_fin)
    // y que la suma de áreas en planta de `Salto-Cota` + `Resto-Cub` iguala exactamente 8 * 12 = 96.0 m²
    double area_ventisq_anexo = 0.0;
    bool found_step_trap = false;
    for (const auto& zs : dlg_s.resumen_actual().zonas_superficiales) {
        if (!zs.es_lamina && zs.entidad_id == p_anexo_bajo && zs.codigo_hipotesis == "N_Ventisq") {
            area_ventisq_anexo += zs.area_planta_m2;
            if (zs.tipo_zona == "Salto-Cota" && zs.es_trapecial_variable) {
                P23_ASSERT(zs.q_proy_inicio_kn_m2 > zs.q_proy_fin_kn_m2 * 1.50);
                found_step_trap = true;
            }
        }
    }
    P23_ASSERT(found_step_trap);
    P23_ASSERT(std::abs(area_ventisq_anexo - 96.0) < 1e-3);

    // Confirmar diálogo y verificar equilibrio estático exacto de fuerzas + momentos en los 4 paños (incluyendo leyes trapeciales!)
    P23_ASSERT(app.confirm_generador_nieve_hielo_municipio_3d_dialog());
    const std::size_t n_hips = obra.estructura().hipotesis.size();
    const std::size_t n_csup = obra.estructura().cargas_superficiales.size();
    P23_ASSERT(n_hips >= 6); // PP + N_Unif + N_Asim1 + N_Asim2 + N_Ventisq + H_Hielo + Q_Lluvia
    P23_ASSERT(n_csup >= 12);
    P23_ASSERT(!app.last_exported_payload().empty());

    for (std::uint32_t pid : {p_lima_izq, p_lima_der, p_faldon_ext, p_anexo_bajo}) {
        const auto eq = PanelLoadDistributionEngine::verificar_equilibrio_estatico_reparto(
            *obra.find_panyo(pid),
            obra.estructura().cargas_superficiales,
            obra.estructura().cargas_lineales,
            obra.estructura().barras,
            obra.estructura().nudos);
        P23_ASSERT(eq.en_equilibrio);
    }

    // Re-aplicar es idempotente (no duplica hipótesis `[Nieve3D]`)
    P23_ASSERT(app.open_generador_nieve_hielo_municipio_3d_dialog(1));
    P23_ASSERT(app.confirm_generador_nieve_hielo_municipio_3d_dialog());
    P23_ASSERT(obra.estructura().hipotesis.size() == n_hips);
    P23_ASSERT(obra.estructura().cargas_superficiales.size() == n_csup);

    // Verificar además que al guardar y leer en binario `.ed3` se regenera automáticamente la malla MEF de `Lamina3d`
    io::BinaryWriter bw;
    obra.write_binary(bw);
    io::BinaryReader br(bw.buffer());
    Obra obra_reloaded;
    P23_ASSERT(obra_reloaded.read_binary(br));
    P23_ASSERT(!obra_reloaded.estructura().laminas.empty());
    P23_ASSERT(!obra_reloaded.estructura().laminas.front().malla.triangulos.empty());
}

} // namespace

void run_panels_surface_loads_phase23_tests() {
    test_cad_polygon_closure_direction_and_closed_loop();
    test_exact_panel_load_distribution_equilibrium();
    test_selective_bar_exclusion_and_visual_markers();
    test_panel_editing_commands_and_serialization();
    test_3d_load_prisms_and_shell_subpolygon_edge_solver();
    test_directional_orography_and_international_wind_standards();
    test_global_3d_wind_zoning_panels_shells_and_dialog();
    test_municipal_climatic_database_and_international_snow_ice_rain();
    test_global_3d_snow_drifts_valleys_stepdowns_ice_rain_and_dialog();
}
