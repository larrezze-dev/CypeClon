#include "gui/app_window.hpp"
#include "cad/cad_engine.hpp"
#include "model/structure_elements.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

namespace {

void check(bool cond, const char* expr, const char* file, int line) {
    if (!cond) {
        std::cerr << "[FAIL] " << file << ":" << line << " -> " << expr << "\n";
        std::exit(1);
    }
}

#define TEST_ASSERT(expr) check((expr), #expr, __FILE__, __LINE__)

} // namespace

void run_labels_levels_drawings_phase18_tests() {
    using namespace cypeclon;

    gui::AppWindow app;
    app.load_default_demo_project();
    TEST_ASSERT(app.obra().abierta());
    TEST_ASSERT(!app.obra().estructura().nudos.empty());
    TEST_ASSERT(!app.obra().estructura().barras.empty());

    // =========================================================================
    // 1. A-049: Renderizado en Tiempo Real de Etiquetas, Numeración y Referencias 3D
    //           sobre el Lienzo y Coloreado por Capas (`representar_usando_colores_capas`)
    // =========================================================================
    {
        auto* view = app.mdi_manager().active_view_mut();
        TEST_ASSERT(view != nullptr);
        view->camera.zoom_extents(app.obra().bounding_box(), 1200, 800);

        // Proyección 3D -> 2D con Camera3d::project_to_screen
        const auto& n0 = app.obra().estructura().nudos.front();
        const auto pt2d = view->camera.project_to_screen(n0.pos, 1200, 800);
        TEST_ASSERT(pt2d.x >= 0.0 && pt2d.x <= 1200.0);
        TEST_ASSERT(pt2d.y >= 0.0 && pt2d.y <= 800.0);

        // Activar todas las referencias en ConfiguracionReferenciasLienzo3d
        app.open_gestion_capas_referencias_dialog();
        TEST_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::GestionCapasReferencias);
        auto& ref = app.dlg_gestion_capas_referencias().referencias_mut();
        ref.mostrar_numeracion_nudos = true;
        ref.mostrar_numeracion_barras = true;
        ref.mostrar_perfil_barras = true;
        ref.mostrar_longitud_barras = true;
        ref.mostrar_etiquetas_pilares_vigas = true;
        ref.mostrar_referencias_laminas_panyos = true;
        app.dlg_gestion_capas_referencias().set_representar_usando_colores_capas(true);
        app.confirm_gestion_capas_referencias_dialog();

        TEST_ASSERT(app.representar_usando_colores_capas());
        TEST_ASSERT(app.referencias_lienzo_3d().mostrar_numeracion_nudos);
        TEST_ASSERT(app.referencias_lienzo_3d().mostrar_perfil_barras);
        TEST_ASSERT(app.referencias_lienzo_3d().mostrar_longitud_barras);

        // Añadir una lámina y un paño para verificar también sus referencias proyectadas
        const auto& nudos = app.obra().estructura().nudos;
        if (nudos.size() >= 3) {
            app.obra_mut().add_lamina({nudos[0].pos, nudos[1].pos, nudos[2].pos}, 0.20, "C25/30", 1);
            app.obra_mut().add_panyo({nudos[0].pos, nudos[1].pos, nudos[2].pos}, {1.0, 0.0, 0.0}, 1);
        }

        const auto labels = app.build_projected_viewport_labels(1200, 800);
        TEST_ASSERT(!labels.empty());

        bool found_node_label = false;
        bool found_bar_profile_len = false;
        bool found_shell_or_panel = false;
        for (const auto& lbl : labels) {
            if (lbl.kind == cad::EntityKind::Nudo && lbl.text.rfind("N", 0) == 0) {
                found_node_label = true;
            }
            if (lbl.kind == cad::EntityKind::Barra &&
                lbl.text.find('[') != std::string::npos &&
                lbl.text.find("L = ") != std::string::npos) {
                found_bar_profile_len = true;
            }
            if (lbl.kind == cad::EntityKind::Lamina || lbl.kind == cad::EntityKind::Panyo) {
                found_shell_or_panel = true;
            }
        }
        TEST_ASSERT(found_node_label);
        TEST_ASSERT(found_bar_profile_len);
        TEST_ASSERT(found_shell_or_panel);

        // Verificar coloreado por capas en SceneTessellator::build_scene y bloqueo de capa en CadPicker
        auto& b0 = app.obra_mut().estructura_mut().barras.front();
        b0.capa_id = 1; // Capa 1
        const auto* capa1 = app.obra().find_capa(1);
        TEST_ASSERT(capa1 != nullptr);

        const auto scene_layer = app.scene_tessellator().build_scene(
            app.obra(),
            view->camera,
            1200,
            800,
            cad::RenderRepresentationMode::AlambricoUnifilar,
            app.build_category_filter(),
            true,
            true,
            &app.dimensions(),
            true);
        TEST_ASSERT(!scene_layer.wireframe_segments.empty());
        bool matched_layer_rgb = false;
        for (const auto& seg : scene_layer.wireframe_segments) {
            if (seg.entity_id == b0.id && seg.color_rgb == capa1->color_rgb) {
                matched_layer_rgb = true;
            }
        }
        TEST_ASSERT(matched_layer_rgb);

        // Bloquear capa 1 y verificar que CadPicker impide seleccionar la barra b0
        for (auto& c : app.obra_mut().estructura_mut().capas) {
            if (c.id == 1) c.bloqueada = true;
        }
        TEST_ASSERT(!cad::CadPicker::is_barra_selectable(app.obra(), b0, app.build_category_filter()));
        for (auto& c : app.obra_mut().estructura_mut().capas) {
            if (c.id == 1) c.bloqueada = false;
        }
        TEST_ASSERT(cad::CadPicker::is_barra_selectable(app.obra(), b0, app.build_category_filter()));
    }

    // =========================================================================
    // 2. A-050: Diálogos Modales Interactivos de Gestión de Niveles/Plantas (`Planos_Niveles`),
    //           Cuadros de Arriostramiento de Tirantes (`Barra_Tirantes`) y Rótulas Plásticas (`PO_rotulas`)
    // =========================================================================
    {
        const std::size_t views_before = app.mdi_manager().views().size();
        app.execute_command("Planos_Niveles");
        TEST_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::NivelesPlantas);
        TEST_ASSERT(!app.dlg_niveles_plantas().niveles().empty());

        const std::size_t n_before = app.dlg_niveles_plantas().niveles().size();
        const auto new_id = app.dlg_niveles_plantas().add_nivel("Planta Cubierta +9.50 m", 9.50, 3.50, 3);
        TEST_ASSERT(new_id > 0);
        TEST_ASSERT(app.dlg_niveles_plantas().niveles().size() == n_before + 1);

        app.dlg_niveles_plantas().set_generar_vistas_2d_al_aplicar(true);
        app.confirm_niveles_plantas_dialog();
        TEST_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::None);
        TEST_ASSERT(app.obra().estructura().niveles.size() == n_before + 1);
        TEST_ASSERT(app.mdi_manager().views().size() > views_before);

        // Cuadros de Arriostramiento de Tirantes y Rótulas Plásticas FEMA 356
        // Crear un recuadro coplanar cerrado con 2 diagonales en cruz de San Andrés
        const auto nA = app.obra_mut().add_nudo({0.0, 20.0, 0.0});
        const auto nB = app.obra_mut().add_nudo({6.0, 20.0, 0.0});
        const auto nC = app.obra_mut().add_nudo({6.0, 20.0, 4.0});
        const auto nD = app.obra_mut().add_nudo({0.0, 20.0, 4.0});
        app.obra_mut().add_barra(nA, nD, "HEB 200", "S275");
        app.obra_mut().add_barra(nB, nC, "HEB 200", "S275");
        app.obra_mut().add_barra(nD, nC, "IPE 200", "S275");
        app.obra_mut().add_barra(nA, nB, "IPE 200", "S275");
        const auto d1 = app.obra_mut().add_barra(nA, nC, "R 20", "S275");
        const auto d2 = app.obra_mut().add_barra(nB, nD, "R 20", "S275");

        app.execute_command("Barra_Tirantes");
        TEST_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::CuadrosTirantesRotulas);
        TEST_ASSERT(app.dlg_cuadros_tirantes_rotulas().active_tab_index() == 0);

        app.dlg_cuadros_tirantes_rotulas().set_barra_diagonal_1_id(d1);
        app.dlg_cuadros_tirantes_rotulas().set_barra_diagonal_2_id(d2);
        const auto ct = app.dlg_cuadros_tirantes_rotulas().validar_y_registrar_cuadro_tirantes(app.obra_mut());
        TEST_ASSERT(ct.geometricamente_valido);
        TEST_ASSERT(!app.obra().estructura().cuadros_tirantes.empty());

        // Pestaña 1: Catálogo de rótulas plásticas FEMA 356 y asignación a barra
        app.execute_command("PO_rotulas");
        TEST_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::CuadrosTirantesRotulas);
        TEST_ASSERT(app.dlg_cuadros_tirantes_rotulas().active_tab_index() == 1);
        const std::size_t cat_before = app.dlg_cuadros_tirantes_rotulas().catalogo_rotulas().size();
        const auto rot_id = app.dlg_cuadros_tirantes_rotulas().add_definicion_rotula(
            "FEMA-356 IPE-300 Custom",
            model::TipoRotulaPlastica::FlexionEjeFuerteM3,
            0.010, 0.025, 0.040, 0.03);
        TEST_ASSERT(rot_id > 0);
        TEST_ASSERT(app.dlg_cuadros_tirantes_rotulas().catalogo_rotulas().size() == cat_before + 1);

        const auto target_bar_id = app.obra().estructura().barras.front().id;
        app.dlg_cuadros_tirantes_rotulas().set_target_barra_ids({target_bar_id});
        app.dlg_cuadros_tirantes_rotulas().set_selected_rotula_index(cat_before);
        app.dlg_cuadros_tirantes_rotulas().set_asignar_en_extremo_inicial(true);
        app.dlg_cuadros_tirantes_rotulas().set_asignar_en_extremo_final(true);
        const std::size_t assigned = app.dlg_cuadros_tirantes_rotulas().asignar_rotula_activa_a_barras_seleccionadas(app.obra_mut());
        TEST_ASSERT(assigned == 1);

        app.confirm_cuadros_tirantes_rotulas_dialog();
        TEST_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::None);
        TEST_ASSERT(!app.obra().estructura().cuadros_tirantes.empty());
        const auto* b_hinged = app.obra().find_barra(target_bar_id);
        TEST_ASSERT(b_hinged != nullptr);
        TEST_ASSERT(b_hinged->rotulas_plasticas.tiene_rotula_ini && b_hinged->rotulas_plasticas.tiene_rotula_fin);
        TEST_ASSERT(b_hinged->rotulas_plasticas.rotula_ini_id == rot_id);
    }

    // =========================================================================
    // 3. A-051: Diálogo Modal Interactivo de Composición y Previsualización Gráfica
    //           de Planos de Obra (`Archivo_Planos`) y Mediciones (`Obra_Mediciones`)
    // =========================================================================
    {
        app.execute_command("Archivo_Planos");
        TEST_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::CompositorPlanosObra);

        auto& comp = app.dlg_compositor_planos_obra();
        comp.set_formato_hoja(io::FormatoHojaPlano::ISO_A0); // ISO A0 (1189x841 mm)
        comp.set_denominador_escala(75.0);                   // 1:75
        comp.set_incluir_estructura_3d(true);
        comp.set_incluir_porticos_vigas(true);
        comp.set_incluir_cuadro_pilares(true);
        comp.set_incluir_uniones_metalicas(true);
        comp.set_incluir_placas_anclaje(true);
        comp.set_incluir_planta_cimentacion(true);
        comp.set_incluir_cuadro_mediciones(true);
        comp.cajetin_mut().empresa = "CYPE Ingenieros — Suite Fase 18";
        comp.recomponer_en_vivo(app.obra());

        TEST_ASSERT(std::abs(comp.hoja_compuesta().ancho_hoja_mm - 1189.0) < 1e-3);
        TEST_ASSERT(std::abs(comp.hoja_compuesta().alto_hoja_mm - 841.0) < 1e-3);
        TEST_ASSERT(comp.hoja_compuesta().cajetin.escala == "1:75");
        TEST_ASSERT(!comp.hoja_compuesta().lineas.empty());
        TEST_ASSERT(!comp.hoja_compuesta().textos.empty());
        TEST_ASSERT(comp.medicion_estructura().peso_total_acero_laminado_kg > 0.0);

        const std::string dxf = comp.exportar_dxf();
        const std::string svg = comp.exportar_svg_dwg();
        const std::string pdf = comp.exportar_pdf();
        TEST_ASSERT(dxf.find("SECTION") != std::string::npos && dxf.find("ENTITIES") != std::string::npos);
        TEST_ASSERT(svg.find("<svg") != std::string::npos);
        TEST_ASSERT(pdf.find("%PDF-") != std::string::npos);

        app.confirm_compositor_planos_obra_dialog("DXF");
        TEST_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::None);
        TEST_ASSERT(!app.last_exported_payload().empty());
    }
}
