#include "gui/app_window.hpp"
#include "cad/cad_engine.hpp"
#include "io/reports_drawings_bim_engine.hpp"
#include "model/structure_elements.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

namespace {

void check_p19(bool cond, const char* expr, const char* file, int line) {
    if (!cond) {
        std::cerr << "[FAIL Phase 19] " << file << ":" << line << " -> " << expr << "\n";
        std::exit(1);
    }
}

#define TEST_ASSERT(expr) check_p19((expr), #expr, __FILE__, __LINE__)

} // namespace

void run_mdi_groups_reports_phase19_tests() {
    using namespace cypeclon;

    gui::AppWindow app;
    app.load_default_demo_project();
    TEST_ASSERT(app.obra().abierta());
    TEST_ASSERT(!app.obra().estructura().nudos.empty());
    TEST_ASSERT(!app.obra().estructura().barras.empty());

    // =========================================================================
    // 1. A-052 (P-20.1 / T-037): Diálogo Modal Interactivo de Creación y Gestión
    //    de Vistas 2D/3D MDI (`Ventana_AbrirNueva`, `Ventana_2D`, `Ventana_3D`,
    //    `Ventana_Seleccionar`, `dispoMDI.dll`)
    // =========================================================================
    {
        const std::size_t initial_views = app.mdi_manager().views().size();
        TEST_ASSERT(initial_views >= 1);

        // 1.1 Abrir diálogo mediante `Ventana_AbrirNueva` y configurar/confirmar Vista 3D General
        TEST_ASSERT(app.execute_command("Ventana_AbrirNueva"));
        TEST_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::GestionVistasMdi);
        auto& dmdi = app.dlg_gestion_vistas_mdi();
        dmdi.set_modo_creacion(gui::ModoCreacionVistaMdi::Vista3dGeneral);
        dmdi.set_titulo_nueva_vista("Vista 3D General Estructura");
        TEST_ASSERT(app.confirm_gestion_vistas_mdi_dialog());
        TEST_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::None);
        TEST_ASSERT(app.mdi_manager().views().size() >= initial_views + 1);
        TEST_ASSERT(app.mdi_manager().active_view() != nullptr);
        TEST_ASSERT(app.mdi_manager().active_view()->title == "Vista 3D General Estructura");
        TEST_ASSERT(app.mdi_manager().active_view()->type == cad::MdiViewType::Vista3dGeneral);

        // 1.2 Crear Vista 3D Parcial de elementos seleccionados (`Ventana_3D`)
        TEST_ASSERT(app.execute_command("Ventana_3D"));
        TEST_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::GestionVistasMdi);
        dmdi.set_modo_creacion(gui::ModoCreacionVistaMdi::Vista3dParcialSeleccion);
        dmdi.set_barras_seleccionadas_ids({1, 2, 3});
        dmdi.set_titulo_nueva_vista("Vista 3D Parcial Pórtico 1");
        const auto id_3d_par = dmdi.crear_nueva_vista(app.obra(), app.mdi_manager());
        TEST_ASSERT(id_3d_par != 0);
        TEST_ASSERT(app.mdi_manager().active_view()->type == cad::MdiViewType::Vista3dParcial);
        TEST_ASSERT(app.mdi_manager().active_view()->filter_bar_ids.size() == 3);

        // 1.3 Crear Vistas 2D Ortogonales paralelas a XY (planta a cota Z), XZ (pórtico en Y) e YZ (pórtico en X) (`Ventana_2D`)
        TEST_ASSERT(app.execute_command("Ventana_2D"));
        TEST_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::GestionVistasMdi);

        dmdi.set_coordenada_plano_ortogonal_m(6.0);
        dmdi.set_modo_creacion(gui::ModoCreacionVistaMdi::Vista2dOrtogonalXY);
        const auto id_xy = dmdi.crear_nueva_vista(app.obra(), app.mdi_manager());
        TEST_ASSERT(id_xy != 0);
        TEST_ASSERT(app.mdi_manager().active_view()->type == cad::MdiViewType::Plano2dXY);
        TEST_ASSERT(std::abs(app.mdi_manager().active_view()->cota_z_m - 6.0) < 1e-6);

        dmdi.set_coordenada_plano_ortogonal_m(6.0);
        dmdi.set_modo_creacion(gui::ModoCreacionVistaMdi::Vista2dOrtogonalXZ);
        const auto id_xz = dmdi.crear_nueva_vista(app.obra(), app.mdi_manager());
        TEST_ASSERT(id_xz != 0);
        TEST_ASSERT(app.mdi_manager().active_view()->type == cad::MdiViewType::Plano2dXZ);

        dmdi.set_coordenada_plano_ortogonal_m(8.0);
        dmdi.set_modo_creacion(gui::ModoCreacionVistaMdi::Vista2dOrtogonalYZ);
        const auto id_yz = dmdi.crear_nueva_vista(app.obra(), app.mdi_manager());
        TEST_ASSERT(id_yz != 0);
        TEST_ASSERT(app.mdi_manager().active_view()->type == cad::MdiViewType::Plano2dYZ);

        // 1.4 Crear Vista 2D de Plano Inclinado definido por 3 puntos y Vista 2D de Pórtico entre 2 nudos
        dmdi.set_modo_creacion(gui::ModoCreacionVistaMdi::Vista2dPlano3Puntos);
        dmdi.set_puntos_plano_inclinado({0.0, 0.0, 6.0}, {8.0, 0.0, 8.0}, {8.0, 12.0, 8.0});
        dmdi.set_titulo_nueva_vista("Faldón Cubierta Izquierdo");
        const auto id_3pt = dmdi.crear_nueva_vista(app.obra(), app.mdi_manager());
        TEST_ASSERT(id_3pt != 0);
        TEST_ASSERT(app.mdi_manager().active_view()->type == cad::MdiViewType::Plano2dInclinado3Puntos);
        TEST_ASSERT(app.mdi_manager().active_view()->contains_point_in_plane({4.0, 6.0, 7.0}));

        dmdi.set_modo_creacion(gui::ModoCreacionVistaMdi::Vista2dPortico2Nudos);
        dmdi.set_nudos_portico(app.obra().estructura().nudos[0].id, app.obra().estructura().nudos[1].id);
        dmdi.set_titulo_nueva_vista("Pórtico Principal Y=0");
        const auto id_port = dmdi.crear_nueva_vista(app.obra(), app.mdi_manager());
        TEST_ASSERT(id_port != 0);
        TEST_ASSERT(app.mdi_manager().active_view()->type == cad::MdiViewType::VistaPortico);

        // 1.5 Selector para activar, renombrar, cerrar y disponer en mosaico/cascada las ventanas MDI abiertas (`Ventana_Seleccionar`)
        TEST_ASSERT(app.execute_command("Ventana_Seleccionar"));
        TEST_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::GestionVistasMdi);
        const std::size_t count_before_close = app.mdi_manager().views().size();
        TEST_ASSERT(count_before_close >= 7);

        dmdi.set_selected_view_index(app.mdi_manager(), 1);
        TEST_ASSERT(dmdi.activar_vista_seleccionada(app.mdi_manager()));
        TEST_ASSERT(app.mdi_manager().active_view_id() == app.mdi_manager().views()[1].id);

        TEST_ASSERT(dmdi.renombrar_vista_seleccionada(app.mdi_manager(), "Vista 3D Renombrada Fase 19"));
        TEST_ASSERT(app.mdi_manager().views()[1].title == "Vista 3D Renombrada Fase 19");

        dmdi.disponer_cascada(app.mdi_manager());
        dmdi.disponer_mosaico_horizontal(app.mdi_manager());
        dmdi.disponer_mosaico_vertical(app.mdi_manager());
        dmdi.disponer_ordenar_cuadricula(app.mdi_manager());

        TEST_ASSERT(dmdi.cerrar_vista_seleccionada(app.mdi_manager()));
        TEST_ASSERT(app.mdi_manager().views().size() == count_before_close - 1);
        app.cancel_modal_dialog();
    }

    // =========================================================================
    // 2. A-053 (P-20.2 / T-038): Diálogo Modal Interactivo de Gestión de Piezas,
    //    Agrupaciones de Barras y Grupos de Flecha (`Barra_CrearPieza`,
    //    `Barra_Agrupar`, `Barra_Desagrupar`, `Barra_Crear_grupo_flecha`, `compflecha.dll`)
    // =========================================================================
    {
        // Crear 2 barras colineales continuas para probar Pieza continua y Grupo de flecha
        const auto n1 = app.obra_mut().add_nudo({0.0, 25.0, 4.0});
        const auto n2 = app.obra_mut().add_nudo({5.0, 25.0, 4.0});
        const auto n3 = app.obra_mut().add_nudo({10.0, 25.0, 4.0});
        const auto b_col1 = app.obra_mut().add_barra(n1, n2, "IPE 240", "S275");
        const auto b_col2 = app.obra_mut().add_barra(n2, n3, "IPE 240", "S275");

        // 2.1 Pestaña 0: Piezas continuas (`Barra_CrearPieza`: crear y dividir piezas colineales)
        TEST_ASSERT(app.execute_command("Barra_CrearPieza"));
        TEST_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::PiezasAgrupacionesFlecha);
        auto& dpaf = app.dlg_piezas_agrupaciones_flecha();
        TEST_ASSERT(dpaf.active_tab_index() == 0);

        dpaf.set_target_barra_ids({b_col1, b_col2});
        dpaf.set_nombre_nueva_pieza("Viga Continua Eje Y=25");
        const std::size_t piezas_before = app.obra().estructura().piezas.size();
        const auto pid = dpaf.crear_pieza_continua(app.obra_mut());
        TEST_ASSERT(pid != 0);
        TEST_ASSERT(app.obra().estructura().piezas.size() == piezas_before + 1);
        TEST_ASSERT(std::abs(app.obra().estructura().piezas.back().longitud_total_m - 10.0) < 1e-6);
        TEST_ASSERT(app.obra().find_barra(b_col1)->pieza_id == pid);
        TEST_ASSERT(app.obra().find_barra(b_col2)->pieza_id == pid);

        // Dividir la pieza continua y verificar que las barras quedan independientes
        TEST_ASSERT(dpaf.dividir_pieza_por_id(app.obra_mut(), pid));
        TEST_ASSERT(app.obra().estructura().piezas.size() == piezas_before);
        TEST_ASSERT(app.obra().find_barra(b_col1)->pieza_id == 0);
        TEST_ASSERT(app.obra().find_barra(b_col2)->pieza_id == 0);

        // Volver a crear la pieza para mantenerla en la obra
        const auto pid2 = dpaf.crear_pieza_continua(app.obra_mut(), {b_col1, b_col2});
        TEST_ASSERT(pid2 != 0);

        // 2.2 Pestaña 1: Agrupaciones de barras (`Barra_Agrupar` / `Barra_Desagrupar`)
        TEST_ASSERT(app.execute_command("Barra_Agrupar"));
        TEST_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::PiezasAgrupacionesFlecha);
        TEST_ASSERT(dpaf.active_tab_index() == 1);

        dpaf.set_nombre_nueva_agrupacion("Dinteles Principales IPE");
        dpaf.set_perfil_agrupacion("IPE 330");
        dpaf.set_material_agrupacion("S355");
        const auto gid = dpaf.agrupar_barras_seleccionadas(app.obra_mut(), {b_col1, b_col2});
        TEST_ASSERT(gid != 0);
        TEST_ASSERT(app.obra().find_barra(b_col1)->agrupacion_id == gid);
        TEST_ASSERT(app.obra().find_barra(b_col2)->agrupacion_id == gid);
        TEST_ASSERT(app.obra().find_barra(b_col1)->perfil == "IPE 330");
        TEST_ASSERT(app.obra().find_barra(b_col2)->perfil == "IPE 330");
        TEST_ASSERT(app.obra().find_barra(b_col1)->material == "S355");

        // Desagrupar mediante `desagrupar_por_id`
        TEST_ASSERT(dpaf.desagrupar_por_id(app.obra_mut(), gid));
        TEST_ASSERT(app.obra().find_barra(b_col1)->agrupacion_id == 0);
        TEST_ASSERT(app.obra().find_barra(b_col2)->agrupacion_id == 0);

        // 2.3 Pestaña 2: Grupos de flecha (`Barra_Crear_grupo_flecha`, secante/tangente y comprobación combinada `compflecha.dll`)
        TEST_ASSERT(app.execute_command("Barra_Crear_grupo_flecha"));
        TEST_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::PiezasAgrupacionesFlecha);
        TEST_ASSERT(dpaf.active_tab_index() == 2);

        dpaf.set_tipo_medicion_flecha(model::TipoMedicionFlecha::SecanteEntreExtremos);
        dpaf.set_divisor_limite_flecha_l_n(400.0);
        const auto fid_sec = dpaf.crear_grupo_flecha_continuo(app.obra_mut(), {b_col1, b_col2});
        TEST_ASSERT(fid_sec != 0);
        TEST_ASSERT(app.obra().find_barra(b_col1)->flecha.grupo_flecha_id == fid_sec);
        TEST_ASSERT(app.obra().find_barra(b_col2)->flecha.grupo_flecha_id == fid_sec);

        const auto res_sec = dpaf.comprobar_flecha_combinada_grupo(
            app.obra(), app.last_solver_summary(), fid_sec);
        TEST_ASSERT(res_sec.grupo_flecha_id == fid_sec);
        TEST_ASSERT(std::abs(res_sec.longitud_total_m - 10.0) < 1e-6);
        TEST_ASSERT(std::abs(res_sec.flecha_admisible_mm - 25.0) < 1e-6); // 10000 mm / 400 = 25.0 mm
        TEST_ASSERT(res_sec.flecha_maxima_calculada_mm > 0.0);
        TEST_ASSERT(!res_sec.resumen.empty());

        // Comprobar también modo Tangente (Voladizo)
        dpaf.set_tipo_medicion_flecha(model::TipoMedicionFlecha::TangenteExtremoInicial);
        dpaf.set_divisor_limite_flecha_l_n(250.0);
        const auto fid_tan = dpaf.crear_grupo_flecha_continuo(app.obra_mut(), {b_col1});
        TEST_ASSERT(fid_tan != 0);
        const auto res_tan = dpaf.comprobar_flecha_combinada_grupo(
            app.obra(), app.last_solver_summary(), fid_tan);
        TEST_ASSERT(res_tan.tipo_medicion == model::TipoMedicionFlecha::TangenteExtremoInicial);
        TEST_ASSERT(std::abs(res_tan.flecha_admisible_mm - 20.0) < 1e-6); // 5000 mm / 250 = 20.0 mm

        TEST_ASSERT(app.confirm_piezas_agrupaciones_flecha_dialog());
        TEST_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::None);
    }

    // =========================================================================
    // 3. A-054 (P-20.3 / T-039): Diálogo Modal Interactivo de Configuración de
    //    Listados de Obra por Capítulos (`Archivo_Listados`, `Ayuda_MemoriaCalculo`,
    //    `listados.dll`, `plalist.dll`)
    // =========================================================================
    {
        TEST_ASSERT(app.execute_command("Archivo_Listados"));
        TEST_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::ConfiguradorListadosObra);

        auto& dlist = app.dlg_configurador_listados_obra();
        TEST_ASSERT(dlist.capitulos_configurables().size() == 12);

        // Por defecto los 12 capítulos están marcados e incluidos en DocumentoListadoObra
        TEST_ASSERT(dlist.documento_actual().capitulos.size() == 12);
        TEST_ASSERT(!dlist.texto_previsualizacion().empty());

        // Desmarcar todos y marcar únicamente 3 capítulos específicos usando los nombres solicitados:
        // DatosGeneralesYNormativa, BarrasYSecciones, MedicionDePerfilesYMateriales
        dlist.seleccionar_todos_los_capitulos(false);
        TEST_ASSERT(dlist.capitulos_seleccionados().empty());

        dlist.set_capitulo_incluido(io::CapituloListadoObra::DatosGeneralesYNormativa, true);
        dlist.set_capitulo_incluido(io::CapituloListadoObra::BarrasYSecciones, true);
        dlist.set_capitulo_incluido(io::CapituloListadoObra::MedicionDePerfilesYMateriales, true);
        TEST_ASSERT(dlist.is_capitulo_incluido(io::CapituloListadoObra::DatosGeneralesYNormativa));
        TEST_ASSERT(dlist.is_capitulo_incluido(io::CapituloListadoObra::BarrasYSecciones));
        TEST_ASSERT(dlist.is_capitulo_incluido(io::CapituloListadoObra::MedicionDePerfilesYMateriales));
        TEST_ASSERT(!dlist.is_capitulo_incluido(io::CapituloListadoObra::NudosYVinculaciones));

        const auto& doc_3 = dlist.regenerar_previsualizacion(
            app.obra(),
            &app.last_solver_summary(),
            &app.last_design_summary(),
            &app.last_baseplates(),
            &app.last_connections(),
            &app.last_foundation_model());
        TEST_ASSERT(doc_3.capitulos.size() == 3);

        // Volver a activar los 12 capítulos (incluyendo LaminasYPanyos, CargasIntroducidas, ComprobacionesEluElsFuego, Cimentacion)
        dlist.seleccionar_todos_los_capitulos(true);
        TEST_ASSERT(dlist.is_capitulo_incluido(io::CapituloListadoObra::LaminasYPanyos));
        TEST_ASSERT(dlist.is_capitulo_incluido(io::CapituloListadoObra::CargasIntroducidas));
        TEST_ASSERT(dlist.is_capitulo_incluido(io::CapituloListadoObra::ComprobacionesEluElsFuego));
        TEST_ASSERT(dlist.is_capitulo_incluido(io::CapituloListadoObra::Cimentacion));

        const auto& doc_12 = dlist.regenerar_previsualizacion(
            app.obra(),
            &app.last_solver_summary(),
            &app.last_design_summary(),
            &app.last_baseplates(),
            &app.last_connections(),
            &app.last_foundation_model());
        TEST_ASSERT(doc_12.capitulos.size() == 12);

        // Exportar en vivo a los 6 formatos: PDF, DOCX, RTF, HTML, TXT y CSV
        const std::string out_pdf  = dlist.exportar_en_formato(io::FormatoExportacionListado::PDF);
        const std::string out_docx = dlist.exportar_en_formato(io::FormatoExportacionListado::DOCX);
        const std::string out_rtf  = dlist.exportar_en_formato(io::FormatoExportacionListado::RTF);
        const std::string out_html = dlist.exportar_en_formato(io::FormatoExportacionListado::HTML);
        const std::string out_txt  = dlist.exportar_en_formato(io::FormatoExportacionListado::TXT);
        const std::string out_csv  = dlist.exportar_en_formato(io::FormatoExportacionListado::CSV);

        TEST_ASSERT(out_pdf.find("%PDF-") != std::string::npos);
        TEST_ASSERT(out_docx.find("<w:document") != std::string::npos);
        TEST_ASSERT(out_rtf.find("{\\rtf1") != std::string::npos);
        TEST_ASSERT(out_html.find("<!DOCTYPE html>") != std::string::npos);
        TEST_ASSERT(out_txt.find("LISTADO DE OBRA CYPE 3D") != std::string::npos);
        TEST_ASSERT(out_csv.find("HEB 240") != std::string::npos);

        TEST_ASSERT(app.confirm_configurador_listados_obra_dialog(io::FormatoExportacionListado::PDF));
        TEST_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::None);
        TEST_ASSERT(app.last_report_document().capitulos.size() == 12);
        TEST_ASSERT(app.last_exported_payload().find("%PDF-") != std::string::npos);
    }
}
