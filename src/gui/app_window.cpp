#include "gui/app_window.hpp"
#include "core/string_utils.hpp"
#include "units/units.hpp"

#include <iostream>

#ifdef _WIN32
#include <windows.h>
#include <commdlg.h>
#include <GL/gl.h>
#endif

namespace cypeclon::gui {

namespace {

std::string FormatDoubleCompact(double val, int max_dec = 2) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(max_dec) << val;
    std::string s = oss.str();
    if (s.find('.') != std::string::npos) {
        while (s.size() > 1 && s.back() == '0') {
            s.pop_back();
        }
        if (!s.empty() && s.back() == '.') {
            s.push_back('0');
        }
    }
    return s;
}

} // namespace

AppWindow::AppWindow() {
    // Al iniciar el programa no debe haber ninguna obra abierta (Pantalla de Bienvenida activa)
    obra_.set_abierta(false);

    // Precargar todos los iconos de ed3dlib.dll y planocim.dll en la caché de componen.dll
    ribbon_.preload_icons(palette_);

    // Poblar especificaciones resumen de compatibilidad desde el catálogo completo
    for (const auto& tab : ribbon_.estructura_tabs()) {
        RibbonTabSpec spec{};
        spec.id = tab.id;
        spec.title = tab.title;
        for (const auto& grp : tab.groups) {
            spec.groups.push_back(grp.title);
        }
        estructura_tabs_.push_back(std::move(spec));
    }

    for (const auto& grp : ribbon_.cimentacion_groups()) {
        cimentacion_groups_.push_back(grp.title);
    }

    docking_.recalculate_layout(1920, 1032, obra_.solapa_activa());
    const auto& mf = docking_.layout().cype_mdi_frame;
    mdi_manager_.set_mdi_frame_rect({mf.x, mf.y, mf.width, mf.height});
    sync_cad_configs_from_docking();
    dlg_datos_generales_.load_from_obra(obra_);
    sync_status_bar();
}

void AppWindow::switch_solapa(model::SolapaActiva nueva_solapa) noexcept {
    obra_.set_solapa_activa(nueva_solapa);
    active_receptor_id_.clear();
    cancel_interactive_tool_step();
    const auto& cur = docking_.layout().cype_aplicacion;
    docking_.recalculate_layout(cur.width, cur.height, nueva_solapa);
    const auto& mf = docking_.layout().cype_mdi_frame;
    mdi_manager_.set_mdi_frame_rect({mf.x, mf.y, mf.width, mf.height});
    sync_status_bar();
}

cad::CadCategoryFilter AppWindow::build_category_filter() const noexcept {
    cad::CadCategoryFilter f{};
    for (const auto& c : docking_.panel_capas().categorias) {
        switch (c.categoria) {
            case CategoriaEstructural::Nudos:
                f.nudos_visible = c.visible;
                f.nudos_bloqueada = c.bloqueada;
                break;
            case CategoriaEstructural::Barras:
                f.barras_visible = c.visible;
                f.barras_bloqueada = c.bloqueada;
                break;
            case CategoriaEstructural::Tirantes:
                f.tirantes_visible = c.visible;
                f.tirantes_bloqueada = c.bloqueada;
                break;
            case CategoriaEstructural::Pilares:
                f.pilares_visible = c.visible;
                f.pilares_bloqueada = c.bloqueada;
                break;
            case CategoriaEstructural::Vigas:
                f.vigas_visible = c.visible;
                f.vigas_bloqueada = c.bloqueada;
                break;
            case CategoriaEstructural::Panyos:
                f.panyos_visible = c.visible;
                f.panyos_bloqueada = c.bloqueada;
                break;
            case CategoriaEstructural::Laminas:
                f.laminas_visible = c.visible;
                f.laminas_bloqueada = c.bloqueada;
                break;
        }
    }
    return f;
}

void AppWindow::sync_cad_configs_from_docking() noexcept {
    const auto& cb = docking_.cad_captures(obra_.solapa_activa());
    auto& sc = snap_engine_.config();
    sc.enabled = cb.activa;
    sc.snap_extremo = cb.extremo;
    sc.snap_punto_medio = cb.punto_medio;
    sc.snap_perpendicular = cb.perpendicular;
    sc.snap_interseccion = cb.interseccion;
    sc.snap_mas_cercano = cb.mas_cercano;
    sc.snap_rastreo_polar = cb.rastreo_polar;
    sc.snap_rejilla = cb.rejilla;
    sc.snap_plantilla_dxf = cb.plantilla_dxf;
}

std::string_view AppWindow::active_solapa_internal_id() const noexcept {
    return (obra_.solapa_activa() == model::SolapaActiva::Estructura)
               ? "METAL3D_ESTRUCTURA"
               : "ID_CIMENTACION";
}

void AppWindow::set_dark_mode(bool dark) noexcept {
    palette_.pnpaleta_set_dark_mode(dark);
}

void AppWindow::close_active_obra() noexcept {
    obra_.set_abierta(false);
    active_modal_ = ActiveModalDialog::None;
    dlg_datos_generales_.set_submodal_activo(SubmodalDatosGenerales::Ninguno);
    active_receptor_id_.clear();
    sync_status_bar();
}

void AppWindow::clear_calculated_results() noexcept {
    last_solver_summary_ = {};
    last_design_summary_ = {};
    last_deformed_scene_ = {};
    last_bar_diagrams_.clear();
    last_shell_isovalues_ = {};
    last_support_reactions_.clear();
    last_utilization_colors_.clear();
    last_baseplates_.clear();
    last_connections_.clear();
    last_foundation_model_ = {};
    last_report_doc_ = {};
    last_exported_payload_.clear();
}

void AppWindow::begin_nueva_obra_flow() noexcept {
    wizard_nueva_obra_.set_modo_seleccionado(ModoCreacionNuevaObra::ObraVacia);
    dlg_datos_generales_.set_submodal_activo(SubmodalDatosGenerales::Ninguno);
    active_modal_ = ActiveModalDialog::NuevaObraClave;
    status_bar_text_ = "Nueva obra: especifique el directorio, clave del fichero .ed3 y descripción.";
}

bool AppWindow::confirm_dialogo_nueva_obra() {
    if (active_modal_ != ActiveModalDialog::NuevaObraClave) {
        return false;
    }
    clear_calculated_results();
    if (!dlg_nueva_obra_.accept(obra_)) {
        return false;
    }
    active_modal_ = ActiveModalDialog::AsistenteNuevaObra;
    status_bar_text_ = "Asistente Nueva obra: seleccione Obra vacía, Introducción automática IFC, Importación DXF/DWG o Generador de Pórticos.";
    return true;
}

bool AppWindow::confirm_asistente_nueva_obra() {
    if (active_modal_ != ActiveModalDialog::AsistenteNuevaObra) {
        return false;
    }
    clear_calculated_results();
    if (wizard_nueva_obra_.modo_seleccionado() == ModoCreacionNuevaObra::GeneradorPorticos) {
        // Fase 14 (A-038): Al confirmar AsistenteNuevaObra con GeneradorPorticos, abrir el diálogo modal interactivo
        // ActiveModalDialog::GeneradorPorticos (y pre-exportar la geometría base a obra_ para que esté disponible de inmediato).
        dlg_generador_porticos_.load_from_config(wizard_nueva_obra_.config_generador_porticos());
        dlg_generador_porticos_.apply_to_obra(obra_);
        dlg_datos_generales_.set_modo_asistente_inicial(true);
        dlg_datos_generales_.set_submodal_activo(SubmodalDatosGenerales::Ninguno);
        dlg_datos_generales_.load_from_obra(obra_);
        active_modal_ = ActiveModalDialog::GeneradorPorticos;
        status_bar_text_ = "Generador de Pórticos (ed3genport): configure pórticos, vanos, correas, nieve y viento.";
        return true;
    }
    if (!wizard_nueva_obra_.apply_creation_mode(obra_)) {
        return false;
    }
    dlg_datos_generales_.set_modo_asistente_inicial(true);
    dlg_datos_generales_.set_submodal_activo(SubmodalDatosGenerales::Ninguno);
    dlg_datos_generales_.load_from_obra(obra_);
    active_modal_ = ActiveModalDialog::DatosGenerales;
    status_bar_text_ = "Datos generales de la obra: configure normas, materiales, acciones y terreno de cimentación.";
    return true;
}

bool AppWindow::confirm_dialogo_datos_generales() {
    if (active_modal_ != ActiveModalDialog::DatosGenerales &&
        active_modal_ != ActiveModalDialog::EstadosLimite &&
        active_modal_ != ActiveModalDialog::GeneradorPorticos) {
        return false;
    }
    if (active_modal_ == ActiveModalDialog::GeneradorPorticos) {
        confirm_generador_porticos_dialog();
    }
    dlg_datos_generales_.set_submodal_activo(SubmodalDatosGenerales::Ninguno);
    dlg_datos_generales_.apply_to_obra(obra_);
    obra_.set_abierta(true);
    active_ed3_path_ = dlg_nueva_obra_.full_ed3_path();
    welcome_.add_recent_file(active_ed3_path_.string(), obra_.datos_generales().descripcion);
    active_modal_ = ActiveModalDialog::None;
    sync_status_bar();
    return true;
}

void AppWindow::step_back_modal_dialog() noexcept {
    if (active_modal_ == ActiveModalDialog::EstadosLimite) {
        active_modal_ = ActiveModalDialog::DatosGenerales;
    } else if (active_modal_ == ActiveModalDialog::DatosGenerales && dlg_datos_generales_.modo_asistente_inicial()) {
        dlg_datos_generales_.set_submodal_activo(SubmodalDatosGenerales::Ninguno);
        if (wizard_nueva_obra_.modo_seleccionado() == ModoCreacionNuevaObra::GeneradorPorticos) {
            active_modal_ = ActiveModalDialog::GeneradorPorticos;
        } else {
            active_modal_ = ActiveModalDialog::AsistenteNuevaObra;
        }
    } else if (active_modal_ == ActiveModalDialog::GeneradorPorticos ||
               active_modal_ == ActiveModalDialog::ImportacionDxfIfc) {
        active_modal_ = ActiveModalDialog::AsistenteNuevaObra;
    } else if (active_modal_ == ActiveModalDialog::AsistenteNuevaObra) {
        active_modal_ = ActiveModalDialog::NuevaObraClave;
    }
    sync_status_bar();
}

void AppWindow::cancel_modal_dialog() noexcept {
    if (active_modal_ == ActiveModalDialog::DatosGenerales &&
        dlg_datos_generales_.submodal_activo() != SubmodalDatosGenerales::Ninguno) {
        dlg_datos_generales_.set_submodal_activo(SubmodalDatosGenerales::Ninguno);
        return;
    }
    if (active_modal_ == ActiveModalDialog::EstadosLimite) {
        active_modal_ = ActiveModalDialog::DatosGenerales;
    } else if (active_modal_ == ActiveModalDialog::ImportacionDxfIfc) {
        active_modal_ = ActiveModalDialog::AsistenteNuevaObra;
    } else {
        if (active_modal_ == ActiveModalDialog::AsistenteNuevaObra ||
            active_modal_ == ActiveModalDialog::GeneradorPorticos ||
            (active_modal_ == ActiveModalDialog::DatosGenerales && dlg_datos_generales_.modo_asistente_inicial())) {
            if (obra_.estructura().nudos.empty() && obra_.estructura().barras.empty()) {
                obra_.set_abierta(false);
            }
        }
        active_modal_ = ActiveModalDialog::None;
    }
    sync_status_bar();
}

bool AppWindow::execute_command(std::string_view command_id) {
    if (command_id == "Archivo_Nuevo" || command_id == "archivo_nuevo") {
        begin_nueva_obra_flow();
        return true;
    }
    if (command_id == "Archivo_GestionArchivos" || command_id == "archivo_abrir" ||
        command_id == "Archivo_Abrir") {
        return open_gestion_archivos_ed3_dialog();
    }
    if (command_id == "Archivo_Guardar" || command_id == "archivo_guardar") {
        return save_active_obra_ed3();
    }
    if (command_id == "Archivo_GuardarComo" || command_id == "archivo_guardar_como") {
        if (!active_ed3_path_.empty()) {
            return save_active_obra_ed3_as(active_ed3_path_);
        }
        return open_gestion_archivos_ed3_dialog();
    }
    if (command_id == "Archivo_Cerrar") {
        close_active_obra();
        return true;
    }
    if (command_id == "Obra_DatosGenerales" || command_id == "datos_generales") {
        if (!obra_.abierta()) {
            begin_nueva_obra_flow();
            return true;
        }
        dlg_datos_generales_.set_modo_asistente_inicial(false);
        dlg_datos_generales_.set_submodal_activo(SubmodalDatosGenerales::Ninguno);
        dlg_datos_generales_.load_from_obra(obra_);
        active_modal_ = ActiveModalDialog::DatosGenerales;
        status_bar_text_ = "Datos generales de la obra (" + obra_.datos_generales().clave + ".ed3)";
        return true;
    }
    if (command_id == "Obra_perfiles_metalicos" || command_id == "Obra_perfiles_madera" ||
        command_id == "Obra_Unidades_Acotacion") {
        if (!obra_.abierta()) {
            begin_nueva_obra_flow();
            return true;
        }
        dlg_datos_generales_.set_modo_asistente_inicial(false);
        dlg_datos_generales_.load_from_obra(obra_);
        if (command_id == "Obra_perfiles_madera") {
            dlg_datos_generales_.set_submodal_activo(SubmodalDatosGenerales::Madera);
        } else if (command_id == "Obra_Unidades_Acotacion") {
            dlg_datos_generales_.set_submodal_activo(SubmodalDatosGenerales::OpcionesCalculo);
        } else {
            dlg_datos_generales_.set_submodal_activo(SubmodalDatosGenerales::Ninguno);
        }
        active_modal_ = ActiveModalDialog::DatosGenerales;
        status_bar_text_ = "Datos generales de la obra (" + obra_.datos_generales().clave + ".ed3)";
        return true;
    }
    if (command_id == "Acciones_EstadosLimite") {
        dlg_datos_generales_.dialogo_estados_limite().load_from_obra(obra_);
        active_modal_ = ActiveModalDialog::EstadosLimite;
        status_bar_text_ = "Estados límite (combinaciones E.L.U. / E.L.S.)";
        return true;
    }
    if (command_id == "Obra_GeneradorPorticos" || command_id == "ed3genport" ||
        command_id == "Generador_Porticos") {
        return open_generador_porticos_dialog();
    }
    if (command_id == "Archivo_ImportarDXF" || command_id == "Obra_ImportarDXF" ||
        command_id == "Obra_ImportarDxfTxt") {
        return open_importacion_dxf_ifc_dialog(ModoCreacionNuevaObra::ImportacionDxfDwgTxt);
    }
    if (command_id == "Archivo_ImportarIFC" || command_id == "Obra_ImportarIFC") {
        return open_importacion_dxf_ifc_dialog(ModoCreacionNuevaObra::IntroduccionAutomaticaIFC);
    }
    // Fase 14 (A-039) & Fase 15 (A-041): Comandos de apertura de diálogos modales de Consulta 3D, Cursor Puntual de Barras, Edición de Zapatas/Placas y Exportación a Disco
    if (command_id == "Calculo_ConsultaResultados3D" || command_id == "Consulta_Resultados_3D") {
        return open_consulta_resultados_3d_dialog();
    }
    if (command_id == "mar3dbarra_esfuerzos_en_posicion" || command_id == "Calculo_CursorEsfuerzosBarra") {
        if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
            last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
        }
        cursor_lectura_barra_activo_ = true;
        active_receptor_id_ = "mar3dbarra_esfuerzos_en_posicion";
        if (!obra_.estructura().barras.empty()) {
            const auto& b0 = obra_.estructura().barras.front();
            query_bar_cursor_at_abscissa(b0.id, 0.5 * obra_.longitud_barra_m(b0.id));
        }
        return true;
    }
    if (command_id == "editar_zapata") {
        active_receptor_id_ = "editar_zapata";
        return open_edicion_cimentacion_dialog(ModoElementoCimentacionModal::Zapata, 0);
    }
    if (command_id == "editar_encepado") {
        active_receptor_id_ = "editar_encepado";
        return open_edicion_cimentacion_dialog(ModoElementoCimentacionModal::Encepado, 0);
    }
    if (command_id == "editar_viga_atado" || command_id == "editar_viga_centradora") {
        active_receptor_id_ = std::string(command_id);
        return open_edicion_cimentacion_dialog(ModoElementoCimentacionModal::VigaCimentacion, 0);
    }
    if (command_id == "editar" && obra_.solapa_activa() == model::SolapaActiva::Cimentacion) {
        active_receptor_id_ = "editar";
        if (!last_foundation_model_.zapatas.empty() || !obra_.cimentacion().elementos.empty()) {
            return open_edicion_cimentacion_dialog(ModoElementoCimentacionModal::Zapata, 0);
        } else if (!last_foundation_model_.encepados.empty()) {
            return open_edicion_cimentacion_dialog(ModoElementoCimentacionModal::Encepado, 0);
        } else {
            return open_edicion_cimentacion_dialog(ModoElementoCimentacionModal::VigaCimentacion, 0);
        }
    }
    if (command_id == "PlacasAnclaje_Editar") {
        active_receptor_id_ = "Placas_Anclaje_editar";
        return open_edicion_placa_anclaje_dialog(0);
    }
    if (command_id == "Archivo_ExportarFichero" || command_id == "Archivo_ExportarListados") {
        return open_exportacion_fichero_dialog(CategoriaExportacionFichero::Listados);
    }
    if (command_id == "Archivo_ExportarPlanos") {
        return open_exportacion_fichero_dialog(CategoriaExportacionFichero::Planos);
    }
    if (command_id == "Archivo_ExportarBIM") {
        return open_exportacion_fichero_dialog(CategoriaExportacionFichero::ModeloBim);
    }
    if (command_id == "Ayuda_MemoriaCalculo" || command_id == "Archivo_Listados") {
        return open_configurador_listados_obra_dialog();
    }
    if (command_id == "Ventana_AbrirNueva" || command_id == "Ventana_2D" ||
        command_id == "Ventana_3D" || command_id == "Ventana_Seleccionar" ||
        command_id == "Ventana_SeleccionarVentana") {
        ModoCreacionVistaMdi modo = ModoCreacionVistaMdi::Vista3dGeneral;
        if (command_id == "Ventana_2D") {
            modo = ModoCreacionVistaMdi::Vista2dOrtogonalXY;
        } else if (command_id == "Ventana_3D") {
            modo = selected_entity_ids(cad::EntityKind::Barra).empty()
                       ? ModoCreacionVistaMdi::Vista3dGeneral
                       : ModoCreacionVistaMdi::Vista3dParcialSeleccion;
        }
        if (command_id == "Ventana_AbrirNueva") {
            const auto id = mdi_manager_.create_view_3d("Vista 3D (" + std::to_string(mdi_manager_.views().size() + 1) + ")");
            open_gestion_vistas_mdi_dialog(modo);
            status_bar_text_ = "Nueva vista MDI abierta: ID " + std::to_string(id) + " (Gestor MDI activo)";
            return true;
        }
        return open_gestion_vistas_mdi_dialog(modo);
    }
    if (command_id == "Barra_CrearPieza" || command_id == "Barra_Agrupar" ||
        command_id == "Barra_Desagrupar" || command_id == "Barra_Crear_grupo_flecha" ||
        command_id == "Barra_Editar_grupo_flecha") {
        active_receptor_id_ = std::string(command_id);
        open_ribbon_submenu_.visible = false;
        if (!selected_entities_.empty()) {
            apply_active_tool_to_current_selection();
        }
        std::size_t tab = 0;
        if (command_id == "Barra_Agrupar" || command_id == "Barra_Desagrupar") {
            tab = 1;
        } else if (command_id == "Barra_Crear_grupo_flecha" || command_id == "Barra_Editar_grupo_flecha") {
            tab = 2;
        }
        if (command_id == "Barra_Desagrupar" && !obra_.estructura().agrupaciones.empty()) {
            push_obra_undo_snapshot("Desagrupar barras");
            obra_.desagrupar_barras(obra_.estructura().agrupaciones.back().id);
        }
        return open_piezas_agrupaciones_flecha_dialog(tab);
    }
    if (command_id == "Archivo_Planos" || command_id == "Obra_Mediciones") {
        return open_compositor_planos_obra_dialog();
    }
    if (command_id == "Planos_Niveles" || command_id == "Obra_Plantas" || command_id == "Obra_niveles") {
        return open_niveles_plantas_dialog();
    }
    if (command_id == "Barra_Tirantes") {
        return open_cuadros_tirantes_rotulas_dialog(0);
    }
    if (command_id == "PO_rotulas" || command_id == "PO_asignar_rotulas") {
        active_receptor_id_ = std::string(command_id);
        return open_cuadros_tirantes_rotulas_dialog(1);
    }

    // Fase 16 (A-042): Comandos de Deshacer / Rehacer (`undoredo.dll`: `desreh_*`)
    if (command_id == "Edicion_Deshacer" || command_id == "Archivo_Deshacer" || command_id == "Undo") {
        return undo_last_action();
    }
    if (command_id == "Edicion_Rehacer" || command_id == "Archivo_Rehacer" || command_id == "Redo") {
        return redo_last_action();
    }

    // Fase 16 (A-043): Diálogo modal de Rejilla 3D (`Planos_Rejilla`) e Importación desde pestaña Geometría (`Obra_Importar`, `Obra_Importar_ascii`)
    if (command_id == "Planos_Rejilla") {
        return open_rejilla_trabajo_dialog();
    }
    if (command_id == "Planos_PlantillasDXF" || command_id == "Obra_PlantillasDXF") {
        return open_plantillas_dxf_y_escalas_cargas_dialog(0);
    }
    if (command_id == "Carga_visible") {
        auto& vis = obra_.estructura_mut().config_vis_cargas;
        vis.mostrar_cargas_visibles = !vis.mostrar_cargas_visibles;
        open_plantillas_dxf_y_escalas_cargas_dialog(1);
        dlg_plantillas_dxf_y_escalas_cargas_.set_cargas_visibles_en_vista(obra_, vis.mostrar_cargas_visibles);
        status_bar_text_ = std::string("Visibilidad de cargas en vista 3D: ") +
                           (vis.mostrar_cargas_visibles ? "ACTIVADA" : "OCULTA");
        return true;
    }
    if (command_id == "Acciones_HipotesisAdicionales" || command_id == "Obra_HipotesisYCombinaciones" ||
        command_id == "Obra_HipotesisAdicionales") {
        return open_hipotesis_y_combinaciones_dialog(0);
    }
    if (command_id == "Obra_Combinaciones" || command_id == "Calculo_CombinacionesELUELS") {
        return open_hipotesis_y_combinaciones_dialog(1);
    }
    if (command_id == "Obra_Importar" || command_id == "Obra_Importar_ascii") {
        return open_importacion_dxf_ifc_dialog(ModoCreacionNuevaObra::ImportacionDxfDwgTxt);
    }

    // Fase 16 (A-044): Comandos de Pushover N2 (`PO_curva_capacidad`, `PO_Combinaciones`), Resistencia al Fuego y Diafragmas
    if (command_id == "PO_curva_capacidad" || command_id == "PO_Combinaciones") {
        return open_pushover_capacidad_dialog();
    }
    if (command_id == "Resistencia_Fuego_Datos_Comprobacion" ||
        command_id == "Resistencia_Fuego_Exposicion_Caras" ||
        command_id == "Resistencia_Fuego_Espesor_Revestimiento" ||
        command_id == "Resistencia_Fuego_Grupos") {
        active_receptor_id_ = std::string(command_id);
        return open_resistencia_fuego_dialog(0);
    }
    if (command_id == "opc_diafragmas" || command_id == "gen_diafrags" ||
        command_id == "mod_ed_diafragma_nudo" || command_id == "Nudo_Ligaduras") {
        if (command_id == "opc_diafragmas" || command_id == "gen_diafrags") {
            push_obra_undo_snapshot("Generar Diafragmas Rígidos");
            obra_.generar_diafragmas_por_niveles(0.05);
        } else {
            if (active_receptor_id_ != command_id) {
                cancel_interactive_tool_step();
            }
            active_receptor_id_ = std::string(command_id);
            open_ribbon_submenu_.visible = false;
        }
        const std::size_t initial_tab = (command_id == "Nudo_Ligaduras") ? 1u : 0u;
        return open_diafragmas_y_ligaduras_dialog(initial_tab);
    }
    if (command_id == "vincular_bim" || command_id == "desvincular_BIM" ||
        command_id == "actualizar_bim" || command_id == "exportar_bim") {
        last_report_doc_ = io::ReportsDrawingsBimEngine::generate_project_report(
            obra_, &last_solver_summary_, &last_design_summary_,
            &last_baseplates_, &last_connections_, &last_foundation_model_);
        last_exported_payload_ = io::ReportsDrawingsBimEngine::export_to_ifc(
            obra_, io::VersionEsquemaIfc::IFC4_ADD2_TC1, &last_foundation_model_, &last_baseplates_);
        return open_bim_server_center_dialog(command_id);
    }

    // Fase 16 (A-045) y Fase 22 (A-063): Diálogo modal de Opciones y Tablas de Armado de Cimentación y Editor Avanzado de Encepados/Pilotes
    if (command_id == "opciones_encepados" || command_id == "encepados_editor_avanzado") {
        return open_opciones_uniones_y_encepados_pilotes_dialog(1);
    }
    if (command_id == "opciones_recubrimientos" || command_id == "opciones_mermas" ||
        command_id == "opciones_hormigon_limpieza" || command_id == "opciones_comprobacion_fisuracion_u" ||
        command_id == "opciones_elemento_aislado" || command_id == "opciones_elemento_lineal" ||
        command_id == "opciones_vigas_centradoras" || command_id == "opciones_vigas_atado") {
        return open_opciones_cimentacion_dialog(0);
    }
    if (command_id == "tablas_armado_zapatas_aisladas" || command_id == "tablas_armado_zapatas_lineales") {
        return open_opciones_cimentacion_dialog(1);
    }
    if (command_id == "tablas_armado_vig_cen" || command_id == "tablas_armado_vig_ata") {
        return open_opciones_cimentacion_dialog(2);
    }

    // Alias normalizados para herramientas interactivas CAD de Fase 14 (A-035)
    std::string normalized_cmd(command_id);
    if (normalized_cmd == "Lamina_Nueva") normalized_cmd = "lamef_nueva_lamina";
    else if (normalized_cmd == "Lamina_Borrar") normalized_cmd = "lamef_borrar";
    else if (normalized_cmd == "Panyo_Nuevo") normalized_cmd = "nuevo_panyo";
    else if (normalized_cmd == "Panyo_Borrar") normalized_cmd = "borrar_panyo";
    else if (normalized_cmd == "nuevo_viga_atado") normalized_cmd = "nueva_viga_atado";
    else if (normalized_cmd == "nuevo_viga_centradora") normalized_cmd = "nueva_viga_centradora";

    auto* item = ribbon_.find_command_mut(normalized_cmd);
    if (!item || !item->enabled) {
        return false;
    }

    if (item->kind == RibbonButtonKind::BotonInterruptor) {
        item->toggled = !item->toggled;
        status_bar_text_ = item->label + (item->toggled ? ": Activado" : ": Desactivado");
        return true;
    }

    if ((item->kind == RibbonButtonKind::SubmenuDesplegable || item->kind == RibbonButtonKind::SubmenuModeless) &&
        !item->children.empty() &&
        !(obra_.solapa_activa() == model::SolapaActiva::Cimentacion && command_id == "dimensionar")) {
        toggle_ribbon_submenu(item->id);
        return true;
    }

    if (item->kind == RibbonButtonKind::ReceptorOpcion) {
        if (active_receptor_id_ != item->id) {
            cancel_interactive_tool_step();
        }
        active_receptor_id_ = item->id;
        open_ribbon_submenu_.visible = false;
    }

    // Comandos de Gestión de Ventanas MDI (Pestaña Ventana — P-04.1 / dispoMDI)
    if (command_id == "Ventana_AbrirNueva") {
        const auto id = mdi_manager_.create_view_3d("Vista 3D (" + std::to_string(mdi_manager_.views().size() + 1) + ")");
        status_bar_text_ = "Nueva vista MDI abierta: ID " + std::to_string(id);
        return true;
    }
    if (command_id == "Ventana_Cerrar") {
        const bool closed = mdi_manager_.close_view(mdi_manager_.active_view_id());
        status_bar_text_ = closed ? "Vista activa cerrada." : "No se puede cerrar la única vista MDI activa.";
        return true;
    }
    if (command_id == "Ventana_Anterior") {
        mdi_manager_.activate_previous();
        if (const auto* av = mdi_manager_.active_view()) {
            status_bar_text_ = "Vista activa: " + av->title;
        }
        return true;
    }
    if (command_id == "Ventana_Siguiente") {
        mdi_manager_.activate_next();
        if (const auto* av = mdi_manager_.active_view()) {
            status_bar_text_ = "Vista activa: " + av->title;
        }
        return true;
    }
    if (command_id == "Ventana_Cascada") {
        mdi_manager_.arrange_cascade();
        status_bar_text_ = "Disposición MDI: Cascada (" + std::to_string(mdi_manager_.views().size()) + " ventanas)";
        return true;
    }
    if (command_id == "Ventana_MosaicoHorizontal") {
        mdi_manager_.arrange_tile_horizontal();
        status_bar_text_ = "Disposición MDI: Mosaico horizontal (" + std::to_string(mdi_manager_.views().size()) + " ventanas)";
        return true;
    }
    if (command_id == "Ventana_MosaicoVertical") {
        mdi_manager_.arrange_tile_vertical();
        status_bar_text_ = "Disposición MDI: Mosaico vertical (" + std::to_string(mdi_manager_.views().size()) + " ventanas)";
        return true;
    }
    if (command_id == "Ventana_OrdenarVentanas") {
        mdi_manager_.arrange_order_grid();
        status_bar_text_ = "Disposición MDI: Ordenar ventanas (" + std::to_string(mdi_manager_.views().size()) + " ventanas)";
        return true;
    }

    // Comandos de Vista 3D y Planos/Niveles/Cotas (P-04.1 / P-04.2)
    if (command_id == "Obra_Vista3D" || command_id == "Obra_Vista3D_vista" ||
        (command_id == "vista_3D" && obra_.solapa_activa() == model::SolapaActiva::Estructura)) {
        if (auto* av = mdi_manager_.active_view_mut()) {
            av->camera.zoom_extents(obra_.bounding_box(), av->rect.width, av->rect.height);
        }
        status_bar_text_ = "Vista 3D de la estructura actualizada.";
        return true;
    }
    if (command_id == "Obra_niveles") {
        return open_niveles_plantas_dialog();
    }
    if (command_id == "Planos_Cotas_Mostrar") {
        dimensions_.show_all();
        status_bar_text_ = "Acotación: todas las cotas visibles.";
        return true;
    }
    if (command_id == "Planos_Cotas_Ocultar") {
        dimensions_.hide_all();
        status_bar_text_ = "Acotación: todas las cotas ocultas.";
        return true;
    }

    // Comandos de Fase 5 (Nudos, Barras, Diafragmas, Pandeo, Biblioteca de Perfiles y Rótulas Plásticas)
    if (command_id == "Obra_reiniciar_numeracion") {
        obra_.reiniciar_numeracion_nudos_y_barras();
        status_bar_text_ = "Numeración de nudos y barras reiniciada.";
        return true;
    }
    if (command_id == "gen_diafrags") {
        const auto creados = obra_.generar_diafragmas_por_niveles();
        status_bar_text_ = "Diafragmas rígidos generados por niveles: " + std::to_string(creados);
        return true;
    }
    if (command_id == "Obra_RepararGeometria") {
        const auto cruces = obra_.generar_nudos_y_dividir_barras_en_cruces();
        status_bar_text_ = "Reparación geométrica: " + std::to_string(cruces) + " intersecciones resueltas.";
        return true;
    }
    if (command_id == "Calculo_AsignaCoefsPan") {
        const auto actualizadas = obra_.calcular_pandeo_automatico_estructura(false, false);
        open_analisis_no_lineal_y_pandeo_barras_dialog(2);
        status_bar_text_ = "Asignación automática de coeficientes β de pandeo: " + std::to_string(actualizadas) + " barras analizadas.";
        return true;
    }
    if (command_id == "Calculo_Empresillado") {
        active_receptor_id_ = "Calculo_Empresillado";
        std::uint32_t target_bid = 0;
        const auto sel_bars = selected_entity_ids(cad::EntityKind::Barra);
        if (!sel_bars.empty()) {
            target_bid = sel_bars.front();
        }
        return open_visor_incidencias_y_empresillado_dialog(1, SubsistemaIncidenciaCalculo::Todos, target_bid);
    }
    if (command_id == "Gestion_biblioteca_perfiles" || command_id == "biblioteca_catalogos") {
        return open_biblioteca_perfiles_dialog(command_id == "biblioteca_catalogos");
    }
    if (command_id == "Obra_Vista3DSeleccionPiezas") {
        return create_partial_3d_view_from_selection();
    }
    if (command_id == "Obra_ListadoElementosSeleccionados") {
        generate_selected_elements_report_text();
        return true;
    }
    if (command_id == "Obra_ExportacionCSVElementosSeleccionados") {
        export_selected_elements_csv();
        return true;
    }
    if (command_id == "Planos_Referencias" || command_id == "Planos_MostrarOcultar" ||
        command_id == "Obra_opcs_numeracion" || command_id == "Obra_EtiquetasVigas") {
        return open_gestion_capas_referencias_dialog();
    }
    if (command_id == "lamef_desc_seccion" || command_id == "lamef_material" ||
        command_id == "lamef_enrase" || command_id == "lamef_vinc_int_aristas" ||
        command_id == "lamef_vinc_ext_aristas" || command_id == "lamef_bandas_integracion" ||
        command_id == "lamef_edfrig" || command_id == "lamef_discretizacion" ||
        command_id == "lamef_ed_angulo_giro_ejes_lamina" || command_id == "lamef_set_arista_define_eje_x") {
        active_receptor_id_ = std::string(command_id);
        return open_propiedades_lamina_mef_dialog(0);
    }
    if (command_id == "Calculo_BibRotulasPlasticas" || command_id == "Barra_rotulas_plasticas") {
        active_receptor_id_ = std::string(command_id);
        return open_cuadros_tirantes_rotulas_dialog(1);
    }

    // Fase 21 (A-058, A-059, A-060): Diálogos Modales de Hipótesis Adicionales y Combinaciones, Plantillas DXF/DWG y Escalas de Cargas, y Análisis Modal/Pandeo Global
    if (command_id == "Acciones_HipotesisAdicionales" || command_id == "Obra_HipotesisYCombinaciones" ||
        command_id == "Obra_HipotesisAdicionales") {
        return open_hipotesis_y_combinaciones_dialog(0);
    }
    if (command_id == "Obra_Combinaciones" || command_id == "Calculo_CombinacionesELUELS") {
        return open_hipotesis_y_combinaciones_dialog(1);
    }
    if (command_id == "Planos_PlantillasDXF" || command_id == "Obra_PlantillasDXF") {
        return open_plantillas_dxf_y_escalas_cargas_dialog(0);
    }
    if (command_id == "Carga_visible") {
        auto& vis = obra_.estructura_mut().config_vis_cargas;
        vis.mostrar_cargas_visibles = !vis.mostrar_cargas_visibles;
        open_plantillas_dxf_y_escalas_cargas_dialog(1);
        dlg_plantillas_dxf_y_escalas_cargas_.set_cargas_visibles_en_vista(obra_, vis.mostrar_cargas_visibles);
        status_bar_text_ = std::string("Visibilidad de cargas en vista 3D: ") +
                           (vis.mostrar_cargas_visibles ? "ACTIVADA" : "OCULTA");
        return true;
    }

    // Comandos de Fase 6, Fase 7 y Fase 21 (Láminas, Paños, Cargas, Hipótesis y Escalas)
    if (command_id == "Carga_hipotesis_vista") {
        auto& vis = obra_.estructura_mut().config_vis_cargas;
        const auto& hips = obra_.estructura().hipotesis;
        if (!hips.empty()) {
            vis.hipotesis_activa_vista_id = (vis.hipotesis_activa_vista_id % static_cast<std::uint32_t>(hips.size())) + 1;
        }
        open_hipotesis_y_combinaciones_dialog(0);
        dlg_plantillas_dxf_y_escalas_cargas_.load_from_obra_and_cad(
            obra_, dxf_template_, snap_engine_.config(), 1);
        status_bar_text_ = "Hipótesis de carga activa en vista: ID " + std::to_string(vis.hipotesis_activa_vista_id);
        return true;
    }
    if (command_id == "Carga_escalas") {
        open_plantillas_dxf_y_escalas_cargas_dialog(1);
        const auto& vis = obra_.estructura().config_vis_cargas;
        status_bar_text_ = "Escalas de dibujo de cargas (Puntual=" + std::to_string(vis.escala_cargas_puntuales) +
                           ", Lineal=" + std::to_string(vis.escala_cargas_lineales) +
                           ", Superficial=" + std::to_string(vis.escala_cargas_superficiales) + ")";
        return true;
    }
    if (command_id == "Carga_viento_global_3d") {
        return open_generador_viento_3d_y_orografia_dialog(0);
    }

    // Comandos de Fase 8 y Fase 21 (Cálculo Matricial 3D, MEF, Estabilidad Global/Pandeo y Sismo Dinámico Modal Espectral — P-09.1 / P-09.2 / P-22.3)
    if (command_id == "Calculo_calcular" || command_id == "Calculo_Calcular") {
        if (!obra_.estructura().cargas_superficiales.empty()) {
            obra_.actualizar_reparto_cargas_panyos_a_barras();
        }
        last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
        if (obra_.datos_generales().con_sismo_dinamico) {
            last_solver_summary_.analisis_modal = solver::SolverEngine::analyze_modal_spectral(
                obra_, obra_.datos_generales().modos_vibracion_sismo);
        }
        status_bar_text_ = "Cálculo completado: " + std::to_string(last_solver_summary_.dof_count) +
                           " GDL, u_max = " + std::to_string(last_solver_summary_.max_displacement_m * 1000.0) + " mm.";
        return true;
    }
    if (command_id == "Calculo_CalcModal" || command_id == "Calculo_sismo_dinamico") {
        return open_analisis_modal_y_pandeo_global_dialog(0);
    }
    if (command_id == "Calculo_CalcPan") {
        return open_analisis_modal_y_pandeo_global_dialog(1);
    }
    if (command_id == "PO_Calcular") {
        last_solver_summary_.analisis_pushover = solver::SolverEngine::analyze_pushover(obra_);
        status_bar_text_ = "Análisis sísmico estático no lineal Pushover completado (" +
                           std::to_string(last_solver_summary_.analisis_pushover->curva_capacidad.size()) + " pasos).";
        return true;
    }

    // Comandos de Fase 9 y Fase 20 (Comprobación ELU/ELS/Fuego, Selección en Serie y Listados Artículo por Artículo — P-10.1 / P-21.2)
    if (command_id == "Calculo_comprueba_elementos" || command_id == "Calculo_comprobaciones_ELU") {
        if (last_solver_summary_.envolventes_barras.empty() && !obra_.estructura().barras.empty()) {
            last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
        }
        last_design_summary_ = codes::MemberDesignEngine::comprobar_todas_las_barras(obra_, last_solver_summary_);
        last_utilization_colors_ = cad::ResultsVisualizationEngine::generar_mapa_colores_aprovechamiento_barras(
            obra_, last_design_summary_);
        std::uint32_t target_bid = 0;
        const auto sel_bars = selected_entity_ids(cad::EntityKind::Barra);
        if (!sel_bars.empty()) {
            target_bid = sel_bars.front();
        }
        open_comprobacion_barra_detallada_dialog(target_bid);
        status_bar_text_ = "Comprobación de barras completada: " +
                           std::to_string(last_design_summary_.barras_que_cumplen) + "/" +
                           std::to_string(last_design_summary_.comprobaciones_barras.size()) +
                           " cumplen (aprov. máx = " +
                           std::to_string(last_design_summary_.aprovechamiento_maximo_obra_pct) + "%).";
        return true;
    }
    if (command_id == "dimensionamiento_desde_primer_perfil" || command_id == "dimensionamiento_desde_perfil_actual") {
        const auto modo = (command_id == "dimensionamiento_desde_primer_perfil")
                              ? codes::ModoDimensionamientoSerie::DesdePrimerPerfilSerie
                              : codes::ModoDimensionamientoSerie::DesdePerfilActual;
        last_design_summary_ = codes::MemberDesignEngine::dimensionar_estructura_completa(
            obra_, last_solver_summary_, modo, true);
        std::size_t modificados = 0;
        for (const auto& dim : last_design_summary_.dimensionamientos_barras) {
            if (dim.perfil_modificado) {
                ++modificados;
            }
        }
        status_bar_text_ = "Dimensionamiento óptimo completado: " +
                           std::to_string(modificados) +
                           " perfiles actualizados.";
        return true;
    }
    if (command_id == "Calculo_Dimensionar_revestimiento_incendio") {
        if (last_solver_summary_.envolventes_barras.empty() && !obra_.estructura().barras.empty()) {
            last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
        }
        last_design_summary_ = codes::MemberDesignEngine::comprobar_todas_las_barras(obra_, last_solver_summary_);
        status_bar_text_ = "Dimensionamiento de revestimiento de protección al fuego completado.";
        return true;
    }
    if (command_id == "pilares_armaduras" || command_id == "pilares_calc") {
        if (command_id == "pilares_calc") {
            if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
                last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
            }
            dlg_editor_pilar_hormigon_.load_from_obra(obra_, last_solver_summary_, 0, 0);
            dlg_editor_pilar_hormigon_.dimensionar_en_vivo(obra_, last_solver_summary_, false);
            dlg_editor_pilar_hormigon_.apply_to_obra(obra_, last_solver_summary_);
            status_bar_text_ = "Dimensionamiento de Pilares H.A. completado: " + dlg_editor_pilar_hormigon_.diagnostico_en_vivo();
            return true;
        }
        active_receptor_id_ = "pilares_armaduras";
        return open_editor_pilar_hormigon_dialog(0, 0);
    }
    if (command_id == "pilares_bloquear" || command_id == "pilares_desbloquear") {
        const bool bloq = (command_id == "pilares_bloquear");
        for (auto& p : obra_.estructura_mut().pilares) {
            p.bloqueado_armado = bloq;
        }
        dlg_editor_pilar_hormigon_.set_bloqueado_armado(bloq);
        status_bar_text_ = bloq ? "Armaduras de pilares bloqueadas." : "Armaduras de pilares desbloqueadas.";
        return true;
    }
    if (command_id == "pv_ed_editar_todos_portico" || command_id == "pv_ed_editar_porticos_ventana_activa" ||
        command_id == "pv_ed_asignar" || command_id == "pv_calc") {
        if (command_id == "pv_calc") {
            if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
                last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
            }
            dlg_editor_viga_hormigon_.load_from_obra(obra_, last_solver_summary_, 0, 0);
            dlg_editor_viga_hormigon_.dimensionar_en_vivo(obra_, last_solver_summary_);
            dlg_editor_viga_hormigon_.apply_to_obra(obra_, last_solver_summary_);
            status_bar_text_ = "Dimensionamiento de Pórticos de Vigas H.A. completado: " + dlg_editor_viga_hormigon_.diagnostico_en_vivo();
            return true;
        }
        active_receptor_id_ = "pv_ed_editar_todos_portico";
        return open_editor_viga_hormigon_dialog(0, 0);
    }
    if (command_id == "pv_ed_bloquear" || command_id == "pv_ed_desbloquear") {
        const bool bloq = (command_id == "pv_ed_bloquear");
        for (auto& port : obra_.estructura_mut().porticos_vigas) {
            port.bloqueado_armado = bloq;
        }
        dlg_editor_viga_hormigon_.set_bloqueado_armado(bloq);
        status_bar_text_ = bloq ? "Armaduras de pórticos de vigas bloqueadas."
                                : "Armaduras de pórticos de vigas desbloqueadas.";
        return true;
    }

    // Comandos de Fase 10 (Consulta Gráfica de Resultados en Estructura 3D — P-11.1 / T-016)
    if (command_id == "Calculo_Desplazamientos" || command_id == "PO_Desplazamientos" ||
        command_id == "Calculo_ModosVibracion" || command_id == "Calculo_ModosPandeo") {
        if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
            last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
        }
        auto origen = cad::ModoOrigenDeformada::HipotesisSimple;
        if (command_id == "Calculo_ModosVibracion") {
            if (!last_solver_summary_.analisis_modal.has_value()) {
                last_solver_summary_.analisis_modal = solver::SolverEngine::analyze_modal_spectral(
                    obra_, obra_.datos_generales().modos_vibracion_sismo);
            }
            origen = cad::ModoOrigenDeformada::ModoVibracionSismico;
        } else if (command_id == "Calculo_ModosPandeo") {
            if (!last_solver_summary_.analisis_pandeo_global.has_value()) {
                last_solver_summary_.analisis_pandeo_global = solver::SolverEngine::analyze_global_buckling(obra_, {{1, 1.0}});
            }
            origen = cad::ModoOrigenDeformada::ModoPandeoGlobal;
        }
        last_deformed_scene_ = cad::ResultsVisualizationEngine::generar_deformada_3d(
            obra_, last_solver_summary_, origen, 1);
        base_deformed_scene_for_anim_ = last_deformed_scene_;
        status_bar_text_ = "Deformada 3D generada (" + last_deformed_scene_.titulo_caso +
                           ", u_max = " + std::to_string(last_deformed_scene_.desplazamiento_maximo_mm) + " mm).";
        return true;
    }
    if (command_id == "Calculo_Reacciones" || command_id == "PO_Reacciones") {
        if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
            last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
        }
        last_support_reactions_ = cad::ResultsVisualizationEngine::generar_vectores_reacciones_apoyos(
            obra_, last_solver_summary_, 1, false);
        status_bar_text_ = "Consulta gráfica de reacciones en apoyos: " +
                           std::to_string(last_support_reactions_.size()) + " apoyos con reacción.";
        return true;
    }
    if (command_id == "Calculo_esfuerzos" || command_id == "PO_Esfuerzos") {
        if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
            last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
        }
        last_bar_diagrams_ = cad::ResultsVisualizationEngine::generar_diagramas_esfuerzos_barras(
            obra_, last_solver_summary_, cad::ComponenteEsfuerzoBarra::Flector_My, true);
        cursor_lectura_barra_activo_ = true;
        status_bar_text_ = "Diagramas 3D de esfuerzos y envolventes en barras generados (" +
                           std::to_string(last_bar_diagrams_.size()) + " barras). Cursor puntual activo.";
        return true;
    }
    if (command_id == "Calculo_esfuerzos3D" || command_id == "PO_esfuerzos3D" || command_id == "Calculo_Pan_esfuerzos3D") {
        if (last_solver_summary_.resultados_hipotesis.empty() &&
            (!obra_.estructura().barras.empty() || !obra_.estructura().laminas.empty())) {
            last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
        }
        if (last_design_summary_.comprobaciones_barras.empty() && !obra_.estructura().barras.empty()) {
            last_design_summary_ = codes::MemberDesignEngine::comprobar_todas_las_barras(obra_, last_solver_summary_);
        }
        dlg_consulta_resultados_3d_.sync_with_results(obra_, last_solver_summary_);
        if (command_id == "Calculo_Pan_esfuerzos3D") {
            if (!last_solver_summary_.analisis_pandeo_global.has_value()) {
                last_solver_summary_.analisis_pandeo_global = solver::SolverEngine::analyze_global_buckling(obra_, {{1, 1.0}});
            }
            dlg_consulta_resultados_3d_.set_origen_caso(cad::ModoOrigenDeformada::ModoPandeoGlobal);
            dlg_consulta_resultados_3d_.set_caso_o_combinacion_id(1);
        }
        dlg_consulta_resultados_3d_.apply_to_visualization(
            obra_, last_solver_summary_, last_design_summary_,
            last_deformed_scene_, last_bar_diagrams_, last_shell_isovalues_,
            last_support_reactions_, last_utilization_colors_);
        base_deformed_scene_for_anim_ = last_deformed_scene_;
        cursor_lectura_barra_activo_ = true;
        active_modal_ = ActiveModalDialog::ConsultaResultados3d;
        status_bar_text_ = "Vista 3D de Isovalores y Deformada generada (" +
                           std::to_string(last_shell_isovalues_.triangulos.size()) + " triángulos, " +
                           std::to_string(last_shell_isovalues_.isolineas.size()) + " isolíneas).";
        return true;
    }
    if (command_id == "Calculo_listado_modos_vibracion") {
        if (!last_solver_summary_.analisis_modal.has_value()) {
            last_solver_summary_.analisis_modal = solver::SolverEngine::analyze_modal_spectral(
                obra_, obra_.datos_generales().modos_vibracion_sismo);
        }
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(4);
        oss << "=== LISTADO DE MODOS DE VIBRACIÓN Y MASAS PARTICIPATIVAS (sismocal.dll) ===\n";
        for (const auto& m : last_solver_summary_.analisis_modal->modos) {
            oss << "Modo #" << m.modo_index
                << " | T = " << m.periodo_s << " s"
                << " | f = " << m.frecuencia_hz << " Hz"
                << " | Masa Ux = " << m.porcentaje_masa_x << "%"
                << " | Masa Uy = " << m.porcentaje_masa_y << "%\n";
        }
        oss << "Masa acumulada Ux = " << last_solver_summary_.analisis_modal->suma_porcentaje_masa_x
            << "% | Uy = " << last_solver_summary_.analisis_modal->suma_porcentaje_masa_y << "%\n";
        last_exported_payload_ = oss.str();
        status_bar_text_ = "Listado de modos de vibración generado (" +
                           std::to_string(last_solver_summary_.analisis_modal->modos.size()) + " modos).";
        return true;
    }
    if (command_id == "Calculo_mostrar_errores" || command_id == "Calculo_MostrarErrores" ||
        command_id == "uaut_consultar_incidencias") {
        SubsistemaIncidenciaCalculo initial_filter = SubsistemaIncidenciaCalculo::Todos;
        if (command_id == "uaut_consultar_incidencias") {
            initial_filter = SubsistemaIncidenciaCalculo::UnionesYPlacasAnclaje;
        } else if (command_id == "Calculo_MostrarErrores" &&
                   obra_.solapa_activa() == model::SolapaActiva::Cimentacion) {
            initial_filter = SubsistemaIncidenciaCalculo::Cimentacion;
        }
        open_visor_incidencias_y_empresillado_dialog(0, initial_filter, 0);
        last_exported_payload_ = dlg_visor_incidencias_y_empresillado_.generar_informe_texto_incidencias(obra_);
        status_bar_text_ = dlg_visor_incidencias_y_empresillado_.ultimo_mensaje();
        return true;
    }
    if (command_id == "Calculo_CombsANL" || command_id == "Calculo_CfgRendANL") {
        return open_analisis_no_lineal_y_pandeo_barras_dialog(0);
    }
    if (command_id == "Calculo_GruAnPan" || command_id == "Calculo_CombsPanL") {
        return open_analisis_no_lineal_y_pandeo_barras_dialog(1);
    }
    if (command_id == "Calculo_CombsModal") {
        return open_analisis_modal_y_pandeo_global_dialog(0);
    }
    if (command_id == "Ventana_Renombrar") {
        if (auto* av = mdi_manager_.active_view_mut()) {
            mdi_manager_.rename_view(av->id, av->title + " [" + obra_.datos_generales().clave + "]");
            status_bar_text_ = "Ventana MDI renombrada a: " + av->title;
        }
        return true;
    }
    if (command_id == "mar3dbarra_esfuerzos_en_posicion" || command_id == "Calculo_CursorEsfuerzosBarra") {
        if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
            last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
        }
        cursor_lectura_barra_activo_ = true;
        active_receptor_id_ = "mar3dbarra_esfuerzos_en_posicion";
        if (!obra_.estructura().barras.empty()) {
            const auto& b0 = obra_.estructura().barras.front();
            query_bar_cursor_at_abscissa(b0.id, 0.5 * obra_.longitud_barra_m(b0.id));
        }
        return true;
    }

    // -------------------------------------------------------------------------
    // Comandos de Fase 11 (P-12.1): Uniones y Placas de Anclaje (`placancl`, `uniones`, `unionbase`)
    // -------------------------------------------------------------------------
    if (command_id == "Placas_Anclaje_generar" || command_id == "Placas_Anclaje_dimensionar" ||
        command_id == "Placas_Anclaje_comprobar" || command_id == "Placas_Anclaje_editar" ||
        command_id == "Placas_Anclaje_igualar" || command_id == "Placas_Anclaje_borrar") {
        if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
            last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
        }
        if (command_id == "Placas_Anclaje_borrar") {
            last_baseplates_.clear();
            status_bar_text_ = "Placas de anclaje borradas.";
            return true;
        }
        if (last_baseplates_.empty() || command_id == "Placas_Anclaje_generar") {
            last_baseplates_ = connections::ConnectionsEngine::generar_todas_las_placas_anclaje(obra_);
        }
        if (command_id == "Placas_Anclaje_editar") {
            open_edicion_placa_anclaje_dialog(0);
        }
        if (command_id == "Placas_Anclaje_igualar" && last_baseplates_.size() >= 2) {
            connections::ConnectionsEngine::igualar_placas_anclaje(last_baseplates_.front(), last_baseplates_, {});
        }
        std::size_t cumplen = 0;
        for (auto& pl : last_baseplates_) {
            const auto r = (command_id == "Placas_Anclaje_dimensionar")
                ? connections::ConnectionsEngine::dimensionar_placa_anclaje(obra_, pl, last_solver_summary_)
                : connections::ConnectionsEngine::comprobar_placa_anclaje(obra_, pl, last_solver_summary_);
            if (r.cumple_global) {
                ++cumplen;
            }
        }
        status_bar_text_ = "Placas de anclaje procesadas: " + std::to_string(cumplen) + "/" +
                           std::to_string(last_baseplates_.size()) + " cumplen todas las comprobaciones ELU.";
        return true;
    }
    if (command_id == "ued_generar" || command_id == "uaut_analizar" || command_id == "uniones_ed_calc" ||
        command_id == "ued_nueva" || command_id == "ued_editar" || command_id == "uaut_consulta_uniones" ||
        command_id == "uaut_consulta_uniones_sin_calculo" || command_id == "ued_analisis_rigidez_rotacional" ||
        command_id == "uaut_analisis_rigidez_rotacional" || command_id == "ued_agrupar" ||
        command_id == "ued_desagrupar" || command_id == "ued_bloquear" || command_id == "ued_desbloquear" ||
        command_id == "ued_Buscar" || command_id == "uaut_opcs_calculo") {
        if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
            last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
        }
        if (last_connections_.empty() || command_id == "ued_generar" || command_id == "uaut_analizar" || command_id == "uniones_ed_calc") {
            last_connections_ = connections::ConnectionsEngine::detectar_y_generar_uniones_obra(obra_, last_solver_summary_);
        }
        if (command_id == "uaut_opcs_calculo" || command_id == "ued_agrupar" ||
            command_id == "ued_desagrupar" || command_id == "ued_Buscar") {
            active_receptor_id_ = std::string(command_id);
            open_opciones_uniones_y_encepados_pilotes_dialog(0);
            if (command_id == "ued_agrupar") {
                const auto n_grp = dlg_opciones_uniones_y_encepados_pilotes_.agrupar_uniones_por_tipologia(last_connections_);
                status_bar_text_ = "Uniones agrupadas en " + std::to_string(n_grp) + " tipos equivalentes.";
            } else if (command_id == "ued_desagrupar") {
                dlg_opciones_uniones_y_encepados_pilotes_.desagrupar_todas_las_uniones(last_connections_);
                status_bar_text_ = dlg_opciones_uniones_y_encepados_pilotes_.ultimo_mensaje();
            }
            return true;
        }
        if (command_id == "ued_editar" || command_id == "ued_nueva" || command_id == "uaut_consulta_uniones") {
            active_receptor_id_ = std::string(command_id);
            return open_editor_union_metalica_dialog(0);
        }
        if (command_id == "ued_bloquear" || command_id == "ued_desbloquear") {
            const bool bloq = (command_id == "ued_bloquear");
            for (auto& u : last_connections_) {
                u.bloqueada = bloq;
            }
            dlg_editor_union_metalica_.set_bloqueada(bloq);
            status_bar_text_ = bloq ? "Uniones bloqueadas." : "Uniones desbloqueadas.";
            return true;
        }
        if (command_id == "ued_analisis_rigidez_rotacional" || command_id == "uaut_analisis_rigidez_rotacional") {
            const auto n_act = connections::ConnectionsEngine::aplicar_rigideces_rotacionales_propuestas_a_obra(obra_, last_connections_);
            status_bar_text_ = "Rigideces rotacionales Sj aplicadas a " + std::to_string(n_act) + " extremos de piezas.";
            return true;
        }
        std::size_t cumplen = 0;
        for (const auto& u : last_connections_) {
            if (u.cumple_global) {
                ++cumplen;
            }
        }
        status_bar_text_ = "Uniones estructurales dimensionadas: " + std::to_string(cumplen) + "/" +
                           std::to_string(last_connections_.size()) + " nudos resueltos satisfactoriamente.";
        return true;
    }

    // -------------------------------------------------------------------------
    // Comandos de Fase 12 (P-13.1 / T-018): Solapa Cimentación (`planocim`, `arranque`, `zptipos`, `encepado`, `vigacim`)
    // -------------------------------------------------------------------------
    if (command_id == "generar_zapatas_y_vigas" || command_id == "eliminar_solapes" ||
        (obra_.solapa_activa() == model::SolapaActiva::Cimentacion &&
         (command_id == "comprobar" || command_id == "dimensionar" || command_id == "vista_3D"))) {
        if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
            last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
        }
        if (command_id == "generar_zapatas_y_vigas" ||
            (last_foundation_model_.zapatas.empty() && last_foundation_model_.encepados.empty())) {
            last_foundation_model_ = foundation::FoundationEngine::generate_automatic_foundation(
                obra_, &last_solver_summary_, false, true);
            obra_.cimentacion_mut().elementos.clear();
            for (const auto& zp : last_foundation_model_.zapatas) {
                if (!zp.nudos_arranque_ids.empty()) {
                    obra_.add_elemento_cimentacion(
                        model::TipoElementoCimentacion::ZapataHormigonArmado,
                        zp.nudos_arranque_ids.front(),
                        zp.ancho_x_m, zp.ancho_y_m, zp.canto_total_m);
                }
            }
        }
        if (command_id == "eliminar_solapes") {
            const auto unidos = foundation::FoundationEngine::resolve_overlapping_footings(last_foundation_model_);
            foundation::FoundationEngine::check_all_foundation(last_foundation_model_, obra_.datos_generales());
            status_bar_text_ = "Eliminación de solapes en cimentación: " + std::to_string(unidos) +
                               " zapatas combinadas.";
            return true;
        }
        if (command_id == "comprobar") {
            foundation::FoundationEngine::check_all_foundation(last_foundation_model_, obra_.datos_generales());
            status_bar_text_ = "Comprobación de cimentación completada (" +
                               std::to_string(last_foundation_model_.resultados_zapatas.size()) + " zapatas, " +
                               std::to_string(last_foundation_model_.resultados_encepados.size()) + " encepados, " +
                               std::to_string(last_foundation_model_.resultados_vigas.size()) + " vigas).";
            return true;
        }
        if (command_id == "dimensionar") {
            foundation::FoundationEngine::design_all_foundation(obra_, last_foundation_model_);
            status_bar_text_ = "Dimensionamiento completo de cimentación: V_horm = " +
                               std::to_string(last_foundation_model_.medicion.volumen_hormigon_total_m3) +
                               " m3, Acero = " +
                               std::to_string(last_foundation_model_.medicion.peso_acero_total_con_mermas_kg) + " kg.";
            return true;
        }
        if (command_id == "vista_3D") {
            const auto scene3d = foundation::FoundationEngine::build_3d_scene(last_foundation_model_);
            status_bar_text_ = "Vista 3D de cimentación generada (" +
                               std::to_string(scene3d.bloques_hormigon.size()) + " bloques, " +
                               std::to_string(scene3d.barras_armadura_3d.size()) + " barras de armado 3D).";
            return true;
        }
        status_bar_text_ = "Generadas " + std::to_string(last_foundation_model_.zapatas.size()) +
                           " zapatas y " + std::to_string(last_foundation_model_.vigas.size()) + " vigas de cimentación.";
        return true;
    }

    // -------------------------------------------------------------------------
    // Comandos de Fase 13 (P-14.1, P-14.2, P-14.3 / T-019): Listados, Planos e Interoperabilidad BIM/CAD
    // -------------------------------------------------------------------------
    if (command_id == "Exportacion_A_Tekla" || command_id == "Exportacion_A_CIS2" ||
        command_id == "Exportacion_A_CSV" || command_id == "exportar_bim" ||
        command_id == "vincular_bim" || command_id == "Ayuda_MemoriaCalculo") {
        last_report_doc_ = io::ReportsDrawingsBimEngine::generate_project_report(
            obra_, &last_solver_summary_, &last_design_summary_,
            &last_baseplates_, &last_connections_, &last_foundation_model_);
        if (command_id == "Exportacion_A_Tekla") {
            last_exported_payload_ = io::ReportsDrawingsBimEngine::export_to_tekla(
                obra_, &last_connections_, &last_baseplates_);
            status_bar_text_ = "Exportación a Tekla Structures generada (" +
                               std::to_string(last_exported_payload_.size()) + " bytes).";
            return true;
        }
        if (command_id == "Exportacion_A_CIS2") {
            last_exported_payload_ = io::ReportsDrawingsBimEngine::export_to_cis2_step(
                obra_, &last_connections_, &last_baseplates_);
            status_bar_text_ = "Exportación a CIS/2 (STEP ISO-10303-21) generada (" +
                               std::to_string(last_exported_payload_.size()) + " bytes).";
            return true;
        }
        if (command_id == "Exportacion_A_CSV") {
            last_exported_payload_ = io::ReportsDrawingsBimEngine::export_report(
                last_report_doc_, io::FormatoExportacionListado::CSV);
            status_bar_text_ = "Exportación a CSV completada (" +
                               std::to_string(last_exported_payload_.size()) + " bytes).";
            return true;
        }
        if (command_id == "exportar_bim" || command_id == "vincular_bim") {
            last_exported_payload_ = io::ReportsDrawingsBimEngine::export_to_ifc(
                obra_, io::VersionEsquemaIfc::IFC4_ADD2_TC1, &last_foundation_model_, &last_baseplates_);
            status_bar_text_ = "Exportación BIM IFC4 + glTF 2.0 completada (" +
                               std::to_string(last_exported_payload_.size()) + " bytes).";
            return true;
        }
        last_exported_payload_ = io::ReportsDrawingsBimEngine::export_report(
            last_report_doc_, io::FormatoExportacionListado::HTML);
        status_bar_text_ = "Listado y Memoria de Cálculo generados (" +
                           std::to_string(last_report_doc_.capitulos.size()) + " capítulos).";
        return true;
    }

    if (item->kind == RibbonButtonKind::ReceptorOpcion) {
        if (!selected_entities_.empty() && apply_active_tool_to_current_selection()) {
            return true;
        }
        status_bar_text_ = "Herramienta activa: " + item->label + " [" + item->id + "]";
    } else {
        status_bar_text_ = "Ejecutado comando: " + item->label + " (" + item->id + ")";
    }
    return true;
}

void AppWindow::sync_status_bar() noexcept {
    if (!obra_.abierta()) {
        status_bar_text_ = std::string(WelcomeScreenModel::kNoWorkStatusMessage);
        return;
    }
    const std::string solapa_str = (obra_.solapa_activa() == model::SolapaActiva::Estructura)
                                       ? "Estructura [METAL3D_ESTRUCTURA]"
                                       : "Cimentación [ID_CIMENTACION]";
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2);
    oss << "Solapa: " << solapa_str
        << " | Unidades: " << units::UnitManager::system_name(obra_.datos_generales().sistema_unidades)
        << " | Nudos: " << obra_.estructura().nudos.size()
        << " | Barras: " << obra_.estructura().barras.size()
        << " | Zapatas: " << obra_.cimentacion().elementos.size()
        << " | Cursor (X,Y,Z): ("
        << drawing_state_.current_cursor_world.x << ", "
        << drawing_state_.current_cursor_world.y << ", "
        << drawing_state_.current_cursor_world.z << ") m";
    if (drawing_state_.current_snap.hit && !drawing_state_.current_snap.tooltip.empty()) {
        oss << " [" << drawing_state_.current_snap.tooltip << "]";
    }
    status_bar_text_ = oss.str();
}

void AppWindow::set_cota_trabajo_actual_m(double z_m) noexcept {
    drawing_state_.cota_trabajo_actual_m = z_m;
    drawing_state_.coord_input_z_m = z_m;
    if (auto* av = mdi_manager_.active_view_mut()) {
        av->cota_z_m = z_m;
        av->plane_origin.z = z_m;
        av->work_plane = core::Plane3d::from_point_and_normal({0.0, 0.0, z_m}, {0.0, 0.0, 1.0});
    }
    sync_status_bar();
}

void AppWindow::cancel_interactive_tool_step() noexcept {
    drawing_state_.has_step1_point = false;
    drawing_state_.step1_nudo_id = 0;
    drawing_state_.rubber_band_length_m = 0.0;
    drawing_state_.polygon_vertices.clear();
    drawing_state_.snapped_to_first_polygon_vertex = false;
    drawing_state_.awaiting_panyo_dir_reparto = false;
    drawing_state_.pending_panyo_id = 0;
    drawing_state_.pending_panyo_vertex_idx = 0;
}

std::uint32_t AppWindow::find_or_create_nudo_at(const core::Vec3d& pos, double tol_m) {
    for (const auto& n : obra_.estructura().nudos) {
        if ((n.pos - pos).norm() <= tol_m) {
            return n.id;
        }
    }
    // En cota Z <= 0.0 m si es el primer nivel de apoyo en cimentación o libre por defecto
    return obra_.add_nudo(pos, model::VinculacionExterior::Libre);
}

cad::SnapResult AppWindow::update_viewport_cursor(int screen_x, int screen_y, int viewport_w, int viewport_h) {
    sync_cad_configs_from_docking();
    const auto* av = mdi_manager_.active_view();
    if (!av || viewport_w <= 0 || viewport_h <= 0) {
        return drawing_state_.current_snap;
    }

    std::optional<core::Vec3d> ref_pt = std::nullopt;
    if (drawing_state_.has_step1_point) {
        ref_pt = drawing_state_.step1_world_pos;
    } else if (!drawing_state_.polygon_vertices.empty()) {
        ref_pt = drawing_state_.polygon_vertices.back();
    }

    const auto cat_filter = build_category_filter();
    drawing_state_.current_snap = snap_engine_.project_cursor_to_snap_or_work_plane(
        obra_,
        static_cast<double>(screen_x),
        static_cast<double>(screen_y),
        av->camera,
        viewport_w,
        viewport_h,
        drawing_state_.cota_trabajo_actual_m,
        ref_pt,
        &dxf_template_,
        cat_filter);

    drawing_state_.snapped_to_first_polygon_vertex = false;
    drawing_state_.current_cursor_world = drawing_state_.current_snap.world_pos;

    // Fase 23 (A-064): Captura exacta en píxeles de pantalla al primer vértice del polígono temporal (`polygon_vertices.front()`)
    if (drawing_state_.polygon_vertices.size() >= 3) {
        const core::Vec3d& v0 = drawing_state_.polygon_vertices.front();
        const core::Vec3d scr_v0 = av->camera.world_to_screen(v0, viewport_w, viewport_h);
        if (scr_v0.z >= -1.0 && scr_v0.z <= 1.0) {
            const double d_px_v0 = std::hypot(static_cast<double>(screen_x) - scr_v0.x,
                                              static_cast<double>(screen_y) - scr_v0.y);
            const double close_tol_px = std::max(14.0, snap_engine_.config().snap_tolerance_px);
            if (d_px_v0 <= close_tol_px) {
                drawing_state_.snapped_to_first_polygon_vertex = true;
                drawing_state_.current_snap.hit = true;
                drawing_state_.current_snap.type = cad::SnapType::Extremo;
                drawing_state_.current_snap.world_pos = v0;
                drawing_state_.current_snap.screen_distance_px = d_px_v0;
                drawing_state_.current_snap.tooltip = "Cerrar polígono (1.er vértice)";
                drawing_state_.current_cursor_world = v0;
            }
        }
    }

    if (ref_pt.has_value()) {
        drawing_state_.rubber_band_length_m = (drawing_state_.current_cursor_world - *ref_pt).norm();
    } else {
        drawing_state_.rubber_band_length_m = 0.0;
    }

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2);
    if (!active_receptor_id_.empty()) {
        oss << "Herramienta: " << active_receptor_id_ << " | ";
    }
    oss << "Cursor (X, Y, Z): ("
        << drawing_state_.current_cursor_world.x << ", "
        << drawing_state_.current_cursor_world.y << ", "
        << drawing_state_.current_cursor_world.z << ") m";
    if (drawing_state_.current_snap.hit) {
        oss << " | Snap: " << drawing_state_.current_snap.tooltip;
    }
    if (ref_pt.has_value()) {
        oss << " | Longitud L = " << drawing_state_.rubber_band_length_m << " m";
    }
    oss << " | Nudos: " << obra_.estructura().nudos.size()
        << " | Barras: " << obra_.estructura().barras.size();
    status_bar_text_ = oss.str();

    // Fase 15 (A-041): Si el cursor de lectura puntual sobre barras está activo (o hay diagramas de esfuerzos),
    // actualizar automáticamente la lectura `mar3dbarra_esfuerzos_en_posicion` sobre la barra bajo el cursor
    if (cursor_lectura_barra_activo_ || !last_bar_diagrams_.empty() ||
        active_receptor_id_ == "mar3dbarra_esfuerzos_en_posicion") {
        update_bar_cursor_from_viewport(screen_x, screen_y, viewport_w, viewport_h);
    }
    return drawing_state_.current_snap;
}

bool AppWindow::close_active_polygon_receptor() {
    if (drawing_state_.polygon_vertices.size() < 3) {
        return false;
    }
    if (active_receptor_id_ == "lamef_nueva_lamina" || active_receptor_id_ == "Lamina_Nueva") {
        const auto lam_id = obra_.add_lamina(
            drawing_state_.polygon_vertices,
            drawing_state_.active_shell_thickness_m,
            drawing_state_.active_shell_material,
            docking_.panel_capas().capa_activa_id);
        const std::size_t n_verts = drawing_state_.polygon_vertices.size();
        drawing_state_.polygon_vertices.clear();
        drawing_state_.rubber_band_length_m = 0.0;
        status_bar_text_ = "Lámina MEF 3D creada: L" + std::to_string(lam_id) +
                           " (" + std::to_string(n_verts) + " vértices, e = " +
                           std::to_string(core::round_decimals(drawing_state_.active_shell_thickness_m, 2)) + " m).";
        return true;
    }
    if (active_receptor_id_ == "nuevo_panyo" || active_receptor_id_ == "Panyo_Nuevo") {
        push_obra_undo_snapshot("Crear Paño 3D");
        core::Vec3d dir_init = drawing_state_.active_panyo_dir_reparto;
        if (dir_init.norm_sq() < 1e-12 && drawing_state_.polygon_vertices.size() >= 2) {
            dir_init = (drawing_state_.polygon_vertices[1] - drawing_state_.polygon_vertices[0]).normalized();
        }
        const auto pan_id = obra_.add_panyo(
            drawing_state_.polygon_vertices,
            dir_init,
            docking_.panel_capas().capa_activa_id);
        const std::size_t n_verts = drawing_state_.polygon_vertices.size();
        drawing_state_.polygon_vertices.clear();
        drawing_state_.snapped_to_first_polygon_vertex = false;
        drawing_state_.rubber_band_length_m = 0.0;
        drawing_state_.awaiting_panyo_dir_reparto = true;
        drawing_state_.pending_panyo_id = pan_id;
        status_bar_text_ = "Paño P" + std::to_string(pan_id) +
                           " (" + std::to_string(n_verts) +
                           " vértices) creado. Haga clic sobre una arista/barra para orientar la dirección de reparto (Enter/Clic derecho para aceptar).";
        return true;
    }
    if (active_receptor_id_ == "crear_limite_por_puntos") {
        push_obra_undo_snapshot("Crear Límite Poligonal de Cimentación");
        model::LimiteCimentacion lim{};
        lim.id = obra_.cimentacion_mut().next_limite_id++;
        lim.cerrado = true;
        for (const auto& v3 : drawing_state_.polygon_vertices) {
            lim.vertices.push_back({v3.x, v3.y});
        }
        obra_.cimentacion_mut().limites.push_back(lim);
        const std::size_t n_verts = drawing_state_.polygon_vertices.size();
        drawing_state_.polygon_vertices.clear();
        drawing_state_.rubber_band_length_m = 0.0;
        const std::size_t clipped = apply_polygonal_limits_to_footings();
        status_bar_text_ = "Límite poligonal de cimentación L" + std::to_string(lim.id) +
                           " (" + std::to_string(n_verts) + " vértices) creado. Zapatas recortadas: " +
                           std::to_string(clipped) + ".";
        return true;
    }
    return false;
}

bool AppWindow::apply_world_point_to_active_receptor(
    const core::Vec3d& world_pt,
    const std::optional<cad::PickHit>& picked_entity
) {
    if (!obra_.abierta() || active_receptor_id_.empty()) {
        return false;
    }

    const std::string& tool = active_receptor_id_;
    drawing_state_.current_cursor_world = world_pt;

    // -------------------------------------------------------------------------
    // 1. NUDOS: Nudo_Nuevo, Nudo_Borrar, Nudo_Mover, Nudo_Describir_Vinc_Ext, Nudo_Describir_Vinc_Int
    // -------------------------------------------------------------------------
    auto find_nudo_near = [&](double max_radius_m = 0.65) -> std::uint32_t {
        if (picked_entity && picked_entity->kind == cad::EntityKind::Nudo) {
            return picked_entity->entity_id;
        }
        std::uint32_t target_nid = 0;
        double best_d = max_radius_m;
        for (const auto& n : obra_.estructura().nudos) {
            const double d = (n.pos - world_pt).norm();
            if (d <= best_d) {
                best_d = d;
                target_nid = n.id;
            }
        }
        return target_nid;
    };

    auto find_barra_near = [&](double max_radius_m = 0.60) -> std::uint32_t {
        if (picked_entity && picked_entity->kind == cad::EntityKind::Barra) {
            return picked_entity->entity_id;
        }
        std::uint32_t target_bid = 0;
        double best_d = max_radius_m;
        for (const auto& b : obra_.estructura().barras) {
            const auto* ni = obra_.find_nudo(b.nudo_inicial_id);
            const auto* nf = obra_.find_nudo(b.nudo_final_id);
            if (!ni || !nf) continue;
            const core::Vec3d ab = nf->pos - ni->pos;
            const double len_sq = ab.norm_sq();
            const double t = (len_sq > 1e-12) ? std::clamp((world_pt - ni->pos).dot(ab) / len_sq, 0.0, 1.0) : 0.0;
            const double d = (world_pt - (ni->pos + ab * t)).norm();
            if (d <= best_d) {
                best_d = d;
                target_bid = b.id;
            }
        }
        return target_bid;
    };

    if (tool == "Nudo_Describir_Vinc_Ext" || tool == "Nudo_Describir_Vinc_Int" ||
        tool == "Carga_nudo_nueva_carga" || tool == "Carga_nudo_editar_carga" ||
        tool == "Carga_nudo_desp_y_giros_prescritos" || tool == "Editar_hipotesis_carga_nudo") {
        const std::uint32_t target_nid = find_nudo_near(0.75);
        if (target_nid != 0) {
            return open_nudo_dialog_for_active_receptor(target_nid);
        }
        status_bar_text_ = tool + ": haga clic sobre un nudo existente.";
        return false;
    }

    if (tool == "Carga_nudo_borrar_carga") {
        const std::uint32_t target_nid = find_nudo_near(0.75);
        if (target_nid != 0) {
            std::vector<std::uint32_t> to_delete;
            for (const auto& cn : obra_.estructura().cargas_nudos) {
                if (cn.nudo_id == target_nid) {
                    to_delete.push_back(cn.id);
                }
            }
            std::size_t removed = 0;
            for (std::uint32_t cid : to_delete) {
                if (obra_.delete_carga_nudo(cid)) {
                    ++removed;
                }
            }
            if (auto* n_mut = obra_.find_nudo_mut(target_nid)) {
                n_mut->vinc_ext_datos.desp_prescrito_m = {0.0, 0.0, 0.0};
                n_mut->vinc_ext_datos.giro_prescrito_rad = {0.0, 0.0, 0.0};
            }
            status_bar_text_ = "Nudo N" + std::to_string(target_nid) + ": " +
                               std::to_string(removed) + " carga(s) puntual(es) eliminada(s).";
            return removed > 0;
        }
        status_bar_text_ = "Carga_nudo_borrar_carga: haga clic sobre un nudo con cargas.";
        return false;
    }

    if (tool == "Calculo_Empresillado") {
        const std::uint32_t target_bid = find_barra_near(0.65);
        if (target_bid != 0) {
            return open_visor_incidencias_y_empresillado_dialog(1, SubsistemaIncidenciaCalculo::Todos, target_bid);
        }
        status_bar_text_ = "Calculo_Empresillado: haga clic sobre una barra compuesta para editar su empresillado.";
        return false;
    }

    if (tool == "Barra_Describir" || tool == "Barra_DescribirMaterial" ||
        tool == "Barra_DescribirEnrase" || tool == "Barra_Pandeo" ||
        tool == "Barra_Pandeo_Lateral" || tool == "Barra_Flecha_Limite" ||
        tool == "Barra_Articular" || tool == "Barra_Empotramiento_Extremos_Pieza" ||
        tool == "Carga_barra_nueva_carga" || tool == "Carga_barra_editar_carga" ||
        tool == "Editar_hipotesis_cargas_barras") {
        const std::uint32_t target_bid = find_barra_near(0.65);
        if (target_bid != 0) {
            return open_barra_dialog_for_active_receptor(target_bid);
        }
        status_bar_text_ = tool + ": haga clic sobre una barra existente.";
        return false;
    }

    if (tool == "Carga_barra_borrar_carga") {
        const std::uint32_t target_bid = find_barra_near(0.65);
        if (target_bid != 0) {
            std::vector<std::uint32_t> to_delete;
            for (const auto& cb : obra_.estructura().cargas_lineales) {
                if (cb.barra_id == target_bid && !cb.generada_por_panyo) {
                    to_delete.push_back(cb.id);
                }
            }
            std::size_t removed = 0;
            for (std::uint32_t cid : to_delete) {
                if (obra_.delete_carga_barra(cid)) {
                    ++removed;
                }
            }
            status_bar_text_ = "Barra B" + std::to_string(target_bid) + ": " +
                               std::to_string(removed) + " carga(s) eliminada(s).";
            return removed > 0;
        }
        status_bar_text_ = "Carga_barra_borrar_carga: haga clic sobre una barra con cargas.";
        return false;
    }

    if (tool == "Carga_barra_activar_desactiva_pp") {
        const std::uint32_t target_bid = find_barra_near(0.65);
        if (target_bid != 0) {
            if (auto* b_mut = obra_.find_barra_mut(target_bid)) {
                b_mut->incluir_peso_propio = !b_mut->incluir_peso_propio;
                status_bar_text_ = "Barra B" + std::to_string(target_bid) + ": peso propio " +
                                   (b_mut->incluir_peso_propio ? "activado." : "desactivado.");
                return true;
            }
        }
        status_bar_text_ = "Carga_barra_activar_desactiva_pp: haga clic sobre una barra.";
        return false;
    }

    if (tool == "Barra_InvertirEjeX") {
        const std::uint32_t target_bid = find_barra_near(0.65);
        if (target_bid != 0 && obra_.invertir_sentido_eje_x_barra(target_bid)) {
            status_bar_text_ = "Barra B" + std::to_string(target_bid) + ": sentido del eje local X invertido.";
            return true;
        }
        status_bar_text_ = "Barra_InvertirEjeX: haga clic sobre una barra para invertir su sentido.";
        return false;
    }

    if (tool == "Nudo_Nuevo") {
        const auto nid = find_or_create_nudo_at(world_pt, 1e-3);
        picker_.rebuild_index(obra_, build_category_filter());
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(2)
            << "Nudo N" << nid << " introducido en ("
            << world_pt.x << ", " << world_pt.y << ", " << world_pt.z << ") m.";
        status_bar_text_ = oss.str();
        return true;
    }

    if (tool == "Nudo_Borrar") {
        std::uint32_t target_nid = 0;
        if (picked_entity && picked_entity->kind == cad::EntityKind::Nudo) {
            target_nid = picked_entity->entity_id;
        } else {
            double best_d = 0.60;
            for (const auto& n : obra_.estructura().nudos) {
                const double d = (n.pos - world_pt).norm();
                if (d <= best_d) {
                    best_d = d;
                    target_nid = n.id;
                }
            }
        }
        if (target_nid != 0 && obra_.delete_nudo(target_nid, true)) {
            picker_.rebuild_index(obra_, build_category_filter());
            status_bar_text_ = "Nudo N" + std::to_string(target_nid) + " eliminado.";
            return true;
        }
        status_bar_text_ = "Nudo_Borrar: haga clic sobre un nudo existente para eliminarlo.";
        return false;
    }

    if (tool == "Nudo_Mover") {
        if (!drawing_state_.has_step1_point) {
            std::uint32_t target_nid = 0;
            if (picked_entity && picked_entity->kind == cad::EntityKind::Nudo) {
                target_nid = picked_entity->entity_id;
            } else {
                double best_d = 0.60;
                for (const auto& n : obra_.estructura().nudos) {
                    const double d = (n.pos - world_pt).norm();
                    if (d <= best_d) {
                        best_d = d;
                        target_nid = n.id;
                    }
                }
            }
            if (target_nid != 0) {
                if (const auto* n = obra_.find_nudo(target_nid)) {
                    drawing_state_.has_step1_point = true;
                    drawing_state_.step1_nudo_id = target_nid;
                    drawing_state_.step1_world_pos = n->pos;
                    status_bar_text_ = "Mover Nudo N" + std::to_string(target_nid) +
                                       ": indique nueva posición destino o desplazamiento (dX, dY, dZ).";
                    return true;
                }
            }
            status_bar_text_ = "Nudo_Mover: seleccione primero el nudo origen que desea mover.";
            return false;
        } else {
            const std::uint32_t nid = drawing_state_.step1_nudo_id;
            drawing_state_.has_step1_point = false;
            drawing_state_.step1_nudo_id = 0;
            drawing_state_.rubber_band_length_m = 0.0;
            if (obra_.move_nudo(nid, world_pt)) {
                picker_.rebuild_index(obra_, build_category_filter());
                std::ostringstream oss;
                oss << std::fixed << std::setprecision(2)
                    << "Nudo N" << nid << " movido a ("
                    << world_pt.x << ", " << world_pt.y << ", " << world_pt.z << ") m.";
                status_bar_text_ = oss.str();
                return true;
            }
            return false;
        }
    }

    // -------------------------------------------------------------------------
    // 2. BARRAS: Barra_Nueva (2 pasos con rubber-band y encadenamiento continuo), Barra_Borrar
    // -------------------------------------------------------------------------
    if (tool == "Barra_Nueva") {
        const std::uint32_t nid = find_or_create_nudo_at(world_pt, 1e-3);
        const auto* n_obj = obra_.find_nudo(nid);
        const core::Vec3d n_pos = n_obj ? n_obj->pos : world_pt;

        if (!drawing_state_.has_step1_point) {
            drawing_state_.has_step1_point = true;
            drawing_state_.step1_nudo_id = nid;
            drawing_state_.step1_world_pos = n_pos;
            picker_.rebuild_index(obra_, build_category_filter());
            std::ostringstream oss;
            oss << std::fixed << std::setprecision(2)
                << "Nueva Barra: nudo inicial N" << nid << " ("
                << n_pos.x << ", " << n_pos.y << ", " << n_pos.z
                << ") m fijado. Indique nudo final (Clic derecho o ESC para terminar cadena).";
            status_bar_text_ = oss.str();
            return true;
        } else {
            if (nid == drawing_state_.step1_nudo_id || (n_pos - drawing_state_.step1_world_pos).norm() < 1e-4) {
                status_bar_text_ = "Nueva Barra: el nudo final debe ser distinto del nudo inicial.";
                return false;
            }
            const std::uint32_t bar_id = obra_.add_barra(
                drawing_state_.step1_nudo_id,
                nid,
                drawing_state_.active_bar_profile,
                drawing_state_.active_bar_material);
            if (auto* b_mut = obra_.find_barra_mut(bar_id)) {
                b_mut->capa_id = docking_.panel_capas().capa_activa_id;
                const core::Vec3d dvec = n_pos - drawing_state_.step1_world_pos;
                if (std::hypot(dvec.x, dvec.y) < 1e-3 && std::abs(dvec.z) > 1e-3) {
                    b_mut->tipo_estructural = model::TipoBarraEstructural::ColumnaPilar;
                } else {
                    b_mut->tipo_estructural = model::TipoBarraEstructural::Viga;
                }
            }
            // Si está activo el interruptor "Generar nudos en cortes entre barras", resolver cruces
            if (const auto* div_cmd = ribbon_.find_command("Barra_ConDivisionBarras"); div_cmd && div_cmd->toggled) {
                obra_.generar_nudos_y_dividir_barras_en_cruces(1e-3);
            }
            const double len_m = (n_pos - drawing_state_.step1_world_pos).norm();
            // Encadenamiento continuo: el nudo final pasa a ser el nudo inicial del siguiente tramo
            drawing_state_.step1_nudo_id = nid;
            drawing_state_.step1_world_pos = n_pos;
            drawing_state_.rubber_band_length_m = 0.0;
            picker_.rebuild_index(obra_, build_category_filter());

            std::ostringstream oss;
            oss << std::fixed << std::setprecision(2)
                << "Barra B" << bar_id << " (" << drawing_state_.active_bar_profile << " "
                << drawing_state_.active_bar_material << ", L = " << len_m
                << " m) creada. Continuando desde N" << nid << " (Clic der./ESC para cortar).";
            status_bar_text_ = oss.str();
            return true;
        }
    }

    if (tool == "Barra_Borrar") {
        std::uint32_t target_bid = 0;
        if (picked_entity && picked_entity->kind == cad::EntityKind::Barra) {
            target_bid = picked_entity->entity_id;
        } else {
            // Buscar barra más cercana al punto 3D world_pt
            double best_d = 0.50;
            for (const auto& b : obra_.estructura().barras) {
                const auto* ni = obra_.find_nudo(b.nudo_inicial_id);
                const auto* nf = obra_.find_nudo(b.nudo_final_id);
                if (!ni || !nf) continue;
                const core::Vec3d ab = nf->pos - ni->pos;
                const double len_sq = ab.norm_sq();
                const double t = (len_sq > 1e-12) ? std::clamp((world_pt - ni->pos).dot(ab) / len_sq, 0.0, 1.0) : 0.0;
                const double d = (world_pt - (ni->pos + ab * t)).norm();
                if (d <= best_d) {
                    best_d = d;
                    target_bid = b.id;
                }
            }
        }
        if (target_bid != 0 && obra_.delete_barra(target_bid)) {
            picker_.rebuild_index(obra_, build_category_filter());
            status_bar_text_ = "Barra B" + std::to_string(target_bid) + " eliminada.";
            return true;
        }
        status_bar_text_ = "Barra_Borrar: haga clic sobre una barra existente para eliminarla.";
        return false;
    }

    // -------------------------------------------------------------------------
    // 3. LÁMINAS, PAÑOS Y LÍMITES DE CIMENTACIÓN: introducción poligonal multiclic, dirección de reparto y borrado
    // -------------------------------------------------------------------------
    if (drawing_state_.awaiting_panyo_dir_reparto &&
        (tool == "nuevo_panyo" || tool == "Panyo_Nuevo" || tool == "seleccionar_direcc_panyo")) {
        if (const auto* pan = obra_.find_panyo(drawing_state_.pending_panyo_id);
            pan && pan->vertices.size() >= 3) {
            const std::uint32_t pid = pan->id;

            // 3.a) Si el usuario ha hecho clic directamente sobre una barra de referencia, orientar paralelo a dicha barra
            if (picked_entity && picked_entity->kind == cad::EntityKind::Barra) {
                if (const auto* b = obra_.find_barra(picked_entity->entity_id)) {
                    const auto* ni = obra_.find_nudo(b->nudo_inicial_id);
                    const auto* nf = obra_.find_nudo(b->nudo_final_id);
                    if (ni && nf && (nf->pos - ni->pos).norm_sq() > 1e-9) {
                        const core::Vec3d dir_b = (nf->pos - ni->pos).normalized();
                        obra_.set_direccion_reparto_panyo(pid, dir_b);
                        obra_.actualizar_reparto_cargas_panyos_a_barras();
                        if (const auto* p_upd = obra_.find_panyo(pid)) {
                            drawing_state_.active_panyo_dir_reparto = p_upd->direccion_reparto;
                        }
                        drawing_state_.awaiting_panyo_dir_reparto = false;
                        drawing_state_.pending_panyo_id = 0;
                        status_bar_text_ = "Paño P" + std::to_string(pid) +
                                           ": dirección de reparto alineada paralela a la Barra B" +
                                           std::to_string(b->id) + ".";
                        return true;
                    }
                }
            }

            // 3.b) Buscar si el punto clicado está próximo a una arista del paño o en su interior
            std::size_t best_edge = 0;
            double best_edge_dist = 1e18;
            for (std::size_t e = 0; e < pan->vertices.size(); ++e) {
                const auto& a = pan->vertices[e];
                const auto& b = pan->vertices[(e + 1) % pan->vertices.size()];
                const core::Vec3d ab = b - a;
                const double lsq = ab.norm_sq();
                const double t = (lsq > 1e-12) ? std::clamp((world_pt - a).dot(ab) / lsq, 0.0, 1.0) : 0.0;
                const double d = (world_pt - (a + ab * t)).norm();
                if (d < best_edge_dist) {
                    best_edge_dist = d;
                    best_edge = e;
                }
            }

            model::Lamina3d dummy_lam{};
            dummy_lam.vertices = pan->vertices;
            const bool inside_pan = model::ShellElementEngine::es_punto_interior_lamina(dummy_lam, world_pt, 0.35);

            if (best_edge_dist <= 0.45) {
                obra_.set_direccion_reparto_por_arista_panyo(pid, best_edge);
                obra_.actualizar_reparto_cargas_panyos_a_barras();
                if (const auto* p_upd = obra_.find_panyo(pid)) {
                    drawing_state_.active_panyo_dir_reparto = p_upd->direccion_reparto;
                }
                drawing_state_.awaiting_panyo_dir_reparto = false;
                drawing_state_.pending_panyo_id = 0;
                status_bar_text_ = "Paño P" + std::to_string(pid) +
                                   ": dirección de reparto alineada con la arista #" +
                                   std::to_string(best_edge + 1) + ".";
                return true;
            }

            if (inside_pan || tool == "seleccionar_direcc_panyo") {
                core::Vec3d ctr{0.0, 0.0, 0.0};
                for (const auto& v : pan->vertices) ctr = ctr + v;
                ctr = ctr * (1.0 / static_cast<double>(pan->vertices.size()));
                core::Vec3d v_dir = world_pt - ctr;
                if (v_dir.norm_sq() < 1e-6) {
                    obra_.set_direccion_reparto_por_arista_panyo(pid, best_edge);
                } else {
                    obra_.set_direccion_reparto_panyo(pid, v_dir.normalized());
                }
                obra_.actualizar_reparto_cargas_panyos_a_barras();
                if (const auto* p_upd = obra_.find_panyo(pid)) {
                    drawing_state_.active_panyo_dir_reparto = p_upd->direccion_reparto;
                }
                drawing_state_.awaiting_panyo_dir_reparto = false;
                drawing_state_.pending_panyo_id = 0;
                status_bar_text_ = "Paño P" + std::to_string(pid) + ": dirección de reparto actualizada.";
                return true;
            }
        }
        // Si el usuario está en `nuevo_panyo` y hace clic fuera del paño recién creado,
        // se da por confirmada la dirección actual y ese clic pasa a ser el vértice #1 del siguiente paño.
        drawing_state_.awaiting_panyo_dir_reparto = false;
        drawing_state_.pending_panyo_id = 0;
    }

    if (tool == "lamef_nueva_lamina" || tool == "Lamina_Nueva" ||
        tool == "nuevo_panyo" || tool == "Panyo_Nuevo" ||
        tool == "crear_limite_por_puntos") {
        // Si ya hay >= 3 vértices y el usuario captura el primer vértice (en píxeles o distancia 3D), cerrar el polígono
        if (drawing_state_.polygon_vertices.size() >= 3 &&
            (drawing_state_.snapped_to_first_polygon_vertex ||
             (world_pt - drawing_state_.polygon_vertices.front()).norm() <= 0.25)) {
            return close_active_polygon_receptor();
        }
        // Evitar duplicar el último vértice consecutivo
        if (!drawing_state_.polygon_vertices.empty() &&
            (world_pt - drawing_state_.polygon_vertices.back()).norm() < 1e-4) {
            return false;
        }
        drawing_state_.polygon_vertices.push_back(world_pt);
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(2)
            << ((tool == "lamef_nueva_lamina" || tool == "Lamina_Nueva")
                    ? "Nueva Lámina"
                    : (tool == "crear_limite_por_puntos" ? "Límite de Cimentación" : "Nuevo Paño"))
            << ": vértice #" << drawing_state_.polygon_vertices.size() << " en ("
            << world_pt.x << ", " << world_pt.y << ", " << world_pt.z
            << ") m. (Clic en 1.er vértice, Enter o Clic derecho con >=3 vértices para cerrar).";
        status_bar_text_ = oss.str();
        return true;
    }

    auto find_lamina_near = [&](double max_radius_m = 2.50) -> std::uint32_t {
        if (picked_entity && picked_entity->kind == cad::EntityKind::Lamina) {
            return picked_entity->entity_id;
        }
        for (const auto& l : obra_.estructura().laminas) {
            if (model::ShellElementEngine::es_punto_interior_lamina(l, world_pt, 0.25)) {
                return l.id;
            }
        }
        std::uint32_t target_lid = 0;
        double best_d = max_radius_m;
        for (const auto& l : obra_.estructura().laminas) {
            if (l.vertices.empty()) continue;
            core::Vec3d c{0.0, 0.0, 0.0};
            for (const auto& v : l.vertices) c = c + v;
            c = c * (1.0 / static_cast<double>(l.vertices.size()));
            const double d = (c - world_pt).norm();
            if (d <= best_d) {
                best_d = d;
                target_lid = l.id;
            }
        }
        return target_lid;
    };

    auto find_panyo_near = [&](double max_radius_m = 2.50) -> std::uint32_t {
        if (picked_entity && picked_entity->kind == cad::EntityKind::Panyo) {
            return picked_entity->entity_id;
        }
        for (const auto& p : obra_.estructura().panyos) {
            if (p.vertices.size() >= 3) {
                model::Lamina3d dummy{};
                dummy.vertices = p.vertices;
                if (model::ShellElementEngine::es_punto_interior_lamina(dummy, world_pt, 0.25)) {
                    return p.id;
                }
            }
        }
        std::uint32_t target_pid = 0;
        double best_d = max_radius_m;
        for (const auto& p : obra_.estructura().panyos) {
            if (p.vertices.empty()) continue;
            core::Vec3d c{0.0, 0.0, 0.0};
            for (const auto& v : p.vertices) c = c + v;
            c = c * (1.0 / static_cast<double>(p.vertices.size()));
            const double d = (c - world_pt).norm();
            if (d <= best_d) {
                best_d = d;
                target_pid = p.id;
            }
        }
        return target_pid;
    };

    if (tool == "nueva_superficie_carga" || tool == "editar_superficie_carga" ||
        tool == "Editar_hipotesis_superficie_carga") {
        const std::uint32_t target_pid = find_panyo_near(3.0);
        if (target_pid != 0) {
            return open_panyo_dialog_for_active_receptor(target_pid);
        }
        status_bar_text_ = tool + ": haga clic sobre un paño existente para configurar su carga superficial.";
        return false;
    }

    if (tool == "borrar_superficie_carga") {
        const std::uint32_t target_pid = find_panyo_near(3.0);
        if (target_pid != 0) {
            std::vector<std::uint32_t> to_delete;
            for (const auto& cs : obra_.estructura().cargas_superficiales) {
                if (cs.panyo_id == target_pid) {
                    to_delete.push_back(cs.id);
                }
            }
            std::size_t removed = 0;
            for (std::uint32_t cid : to_delete) {
                if (obra_.delete_carga_superficial_panyo(cid)) {
                    ++removed;
                }
            }
            obra_.actualizar_reparto_cargas_panyos_a_barras();
            status_bar_text_ = "Paño P" + std::to_string(target_pid) + ": " +
                               std::to_string(removed) + " carga(s) superficial(es) eliminada(s) y reparto actualizado.";
            return removed > 0;
        }
        status_bar_text_ = "borrar_superficie_carga: haga clic sobre un paño con cargas superficiales.";
        return false;
    }

    if (tool == "nueva_carga_lamina" || tool == "editar_carga_lamina" ||
        tool == "editar_hipotesis_cargas_laminas") {
        const std::uint32_t target_lid = find_lamina_near(3.0);
        if (target_lid != 0) {
            return open_lamina_dialog_for_active_receptor(target_lid);
        }
        status_bar_text_ = tool + ": haga clic sobre una lámina existente para configurar su carga.";
        return false;
    }

    if (tool == "borrar_cargas_laminas") {
        const std::uint32_t target_lid = find_lamina_near(3.0);
        if (target_lid != 0) {
            std::vector<std::uint32_t> to_delete;
            for (const auto& cl : obra_.estructura().cargas_laminas) {
                if (cl.lamina_id == target_lid) {
                    to_delete.push_back(cl.id);
                }
            }
            std::size_t removed = 0;
            for (std::uint32_t cid : to_delete) {
                if (obra_.delete_carga_lamina(cid)) {
                    ++removed;
                }
            }
            status_bar_text_ = "Lámina L" + std::to_string(target_lid) + ": " +
                               std::to_string(removed) + " carga(s) eliminada(s).";
            return removed > 0;
        }
        status_bar_text_ = "borrar_cargas_laminas: haga clic sobre una lámina con cargas.";
        return false;
    }

    if (tool == "activar_desactiva_pp_lamina") {
        const std::uint32_t target_lid = find_lamina_near(3.0);
        if (target_lid != 0) {
            if (auto* l_mut = obra_.find_lamina_mut(target_lid)) {
                l_mut->incluir_peso_propio = !l_mut->incluir_peso_propio;
                status_bar_text_ = "Lámina L" + std::to_string(target_lid) + ": peso propio " +
                                   (l_mut->incluir_peso_propio ? "activado." : "desactivado.");
                return true;
            }
        }
        status_bar_text_ = "activar_desactiva_pp_lamina: haga clic sobre una lámina.";
        return false;
    }

    if (tool == "lamef_borrar" || tool == "Lamina_Borrar") {
        const std::uint32_t target_lid = find_lamina_near(2.0);
        if (target_lid != 0 && obra_.delete_lamina(target_lid)) {
            status_bar_text_ = "Lámina L" + std::to_string(target_lid) + " eliminada.";
            return true;
        }
        status_bar_text_ = "Lamina_Borrar: haga clic sobre una lámina para eliminarla.";
        return false;
    }

    if (tool == "borrar_panyo" || tool == "Panyo_Borrar") {
        const std::uint32_t target_pid = find_panyo_near(2.0);
        if (target_pid != 0 && obra_.delete_panyo(target_pid)) {
            status_bar_text_ = "Paño P" + std::to_string(target_pid) + " eliminado.";
            return true;
        }
        status_bar_text_ = "Panyo_Borrar: haga clic sobre un paño para eliminarlo.";
        return false;
    }

    // -------------------------------------------------------------------------
    // 4. SOLAPA CIMENTACIÓN: Zapatas H.A., Zapatas H.M., Encepados y Vigas de Atado/Centradoras
    // -------------------------------------------------------------------------
    auto find_support_nudo_near = [&](const core::Vec3d& pt) -> std::uint32_t {
        if (picked_entity && picked_entity->kind == cad::EntityKind::Nudo) {
            return picked_entity->entity_id;
        }
        std::uint32_t best_id = 0;
        double best_d = 1.25;
        // Priorizar nudos con vinculación exterior
        for (const auto& n : obra_.estructura().nudos) {
            if (n.vinc_ext == model::VinculacionExterior::Libre) continue;
            const double d = (n.pos - pt).norm();
            if (d <= best_d) {
                best_d = d;
                best_id = n.id;
            }
        }
        if (best_id != 0) return best_id;
        for (const auto& n : obra_.estructura().nudos) {
            const double d = (n.pos - pt).norm();
            if (d <= best_d) {
                best_d = d;
                best_id = n.id;
            }
        }
        return best_id;
    };

    if (tool == "nuevo_zapata_horm_arm" || tool == "nuevo_zapata_horm_masa" || tool == "nuevo_encepado") {
        std::uint32_t nid = find_support_nudo_near(world_pt);
        if (nid == 0) {
            // Si no existe un nudo de arranque en ese punto, crear un nudo de apoyo empotrado en Z=0
            nid = obra_.add_nudo({world_pt.x, world_pt.y, 0.0}, model::VinculacionExterior::Empotrado);
        } else if (auto* n_mut = obra_.find_nudo_mut(nid)) {
            if (n_mut->vinc_ext == model::VinculacionExterior::Libre) {
                n_mut->vinc_ext = model::VinculacionExterior::Empotrado;
            }
        }
        const auto* n_arr = obra_.find_nudo(nid);
        const core::Vec2d pos2d{n_arr ? n_arr->pos.x : world_pt.x, n_arr ? n_arr->pos.y : world_pt.y};

        last_foundation_model_.arranques = foundation::FoundationEngine::extract_foundation_starters(
            obra_, &last_solver_summary_, &last_baseplates_);

        if (tool == "nuevo_encepado") {
            const auto cid = obra_.add_elemento_cimentacion(
                model::TipoElementoCimentacion::Encepado, nid, 2.25, 0.95, 0.80);
            foundation::EncepadoCimentacion enc{};
            enc.id = static_cast<std::uint32_t>(last_foundation_model_.encepados.size() + 1);
            enc.referencia = "E" + std::to_string(enc.id);
            enc.nudo_arranque_id = nid;
            enc.centro_planta_m = pos2d;
            foundation::FoundationEngine::populate_pile_positions(enc);
            last_foundation_model_.encepados.push_back(enc);
            foundation::FoundationEngine::check_all_foundation(last_foundation_model_, obra_.datos_generales());
            last_foundation_model_.medicion = foundation::FoundationEngine::compute_foundation_takeoff(last_foundation_model_);
            status_bar_text_ = "Encepado " + enc.referencia + " (ID " + std::to_string(cid) +
                               ") creado en arranque N" + std::to_string(nid) + ".";
            return true;
        } else {
            const auto tipo = (tool == "nuevo_zapata_horm_masa")
                                  ? model::TipoElementoCimentacion::ZapataHormigonMasa
                                  : model::TipoElementoCimentacion::ZapataHormigonArmado;
            const auto cid = obra_.add_elemento_cimentacion(tipo, nid, 1.40, 1.40, 0.55);
            foundation::ZapataCimentacion zp{};
            zp.id = static_cast<std::uint32_t>(last_foundation_model_.zapatas.size() + 1);
            zp.referencia = "Z" + std::to_string(zp.id);
            zp.tipo_material = tipo;
            zp.nudos_arranque_ids = {nid};
            zp.centro_planta_m = pos2d;
            zp.ancho_x_m = 1.40;
            zp.ancho_y_m = 1.40;
            zp.canto_total_m = 0.55;
            zp.contorno_recortado_planta_m = foundation::FoundationEngine::build_footing_rectangle_polygon(zp);
            last_foundation_model_.zapatas.push_back(zp);
            foundation::FoundationEngine::check_all_foundation(last_foundation_model_, obra_.datos_generales());
            last_foundation_model_.medicion = foundation::FoundationEngine::compute_foundation_takeoff(last_foundation_model_);
            status_bar_text_ = ((tipo == model::TipoElementoCimentacion::ZapataHormigonArmado)
                                    ? "Zapata H.A. "
                                    : "Zapata H.M. ") +
                               zp.referencia + " (ID " + std::to_string(cid) + ") creada en arranque N" + std::to_string(nid) + ".";
            return true;
        }
    }

    if (tool == "nueva_viga_atado" || tool == "nueva_viga_centradora" ||
        tool == "nuevo_viga_atado" || tool == "nuevo_viga_centradora") {
        std::uint32_t nid = find_support_nudo_near(world_pt);
        if (nid == 0) {
            status_bar_text_ = "Viga de cimentación: haga clic sobre un nudo de arranque con vinculación exterior.";
            return false;
        }
        const auto* n_arr = obra_.find_nudo(nid);
        if (!drawing_state_.has_step1_point) {
            drawing_state_.has_step1_point = true;
            drawing_state_.step1_nudo_id = nid;
            drawing_state_.step1_world_pos = n_arr ? n_arr->pos : world_pt;
            status_bar_text_ = "Viga de cimentación: arranque inicial N" + std::to_string(nid) +
                               " seleccionado. Haga clic en el segundo arranque.";
            return true;
        } else {
            if (nid == drawing_state_.step1_nudo_id) {
                status_bar_text_ = "Viga de cimentación: el segundo arranque debe ser distinto del primero.";
                return false;
            }
            const bool es_centradora = (tool == "nueva_viga_centradora" || tool == "nuevo_viga_centradora");
            const auto tipo = es_centradora
                                  ? model::TipoElementoCimentacion::VigaCentradora
                                  : model::TipoElementoCimentacion::VigaAtado;
            obra_.add_elemento_cimentacion(tipo, drawing_state_.step1_nudo_id, 0.40, 0.40, 0.50);

            const auto* n_ini = obra_.find_nudo(drawing_state_.step1_nudo_id);
            const double len_m = (n_ini && n_arr) ? (n_arr->pos - n_ini->pos).norm() : 5.0;

            foundation::VigaCimentacion vig{};
            vig.id = static_cast<std::uint32_t>(last_foundation_model_.vigas.size() + 1);
            vig.referencia = (es_centradora ? "VC" : "VA") + std::to_string(vig.id);
            vig.tipo = tipo;
            vig.nudo_ini_id = drawing_state_.step1_nudo_id;
            vig.nudo_fin_id = nid;
            vig.longitud_eje_a_eje_m = len_m;
            vig.longitud_libre_m = std::max(1.0, len_m - 1.20);
            const auto cat_vigas = foundation::FoundationEngine::build_foundation_beam_catalog();
            for (const auto& cv : cat_vigas) {
                if (cv.es_centradora == es_centradora) {
                    vig.seccion_armado = cv;
                    break;
                }
            }
            last_foundation_model_.vigas.push_back(vig);
            last_foundation_model_.arranques = foundation::FoundationEngine::extract_foundation_starters(
                obra_, &last_solver_summary_, &last_baseplates_);
            foundation::FoundationEngine::check_all_foundation(last_foundation_model_, obra_.datos_generales());
            last_foundation_model_.medicion = foundation::FoundationEngine::compute_foundation_takeoff(last_foundation_model_);

            const std::uint32_t n1 = drawing_state_.step1_nudo_id;
            drawing_state_.has_step1_point = false;
            drawing_state_.step1_nudo_id = 0;
            drawing_state_.rubber_band_length_m = 0.0;
            status_bar_text_ = (es_centradora ? "Viga centradora " : "Viga de atado ") + vig.referencia +
                               " creada entre arranques N" + std::to_string(n1) + " y N" + std::to_string(nid) + ".";
            return true;
        }
    }

    if (tool == "borrar" && obra_.solapa_activa() == model::SolapaActiva::Cimentacion) {
        const std::uint32_t nid = find_support_nudo_near(world_pt);
        if (nid != 0) {
            auto& elems = obra_.cimentacion_mut().elementos;
            elems.erase(std::remove_if(elems.begin(), elems.end(),
                                       [nid](const model::ElementoCimentacion& e) { return e.nudo_arranque_id == nid; }),
                        elems.end());
            auto& zaps = last_foundation_model_.zapatas;
            zaps.erase(std::remove_if(zaps.begin(), zaps.end(),
                                      [nid](const foundation::ZapataCimentacion& z) {
                                          return std::find(z.nudos_arranque_ids.begin(), z.nudos_arranque_ids.end(), nid) != z.nudos_arranque_ids.end();
                                      }),
                       zaps.end());
            auto& encs = last_foundation_model_.encepados;
            encs.erase(std::remove_if(encs.begin(), encs.end(),
                                      [nid](const foundation::EncepadoCimentacion& e) { return e.nudo_arranque_id == nid; }),
                       encs.end());
            status_bar_text_ = "Elemento de cimentación en arranque N" + std::to_string(nid) + " eliminado.";
            return true;
        }
    }

    // Fase 14 (A-039): Selección en lienzo 3D de Placas de Anclaje y Elementos de Cimentación para edición modal
    if (tool == "Placas_Anclaje_editar" || tool == "PlacasAnclaje_Editar") {
        const std::uint32_t nid = find_support_nudo_near(world_pt);
        if (nid != 0) {
            return open_edicion_placa_anclaje_dialog(nid);
        }
        return open_edicion_placa_anclaje_dialog(0);
    }

    if (tool == "editar_zapata") {
        const std::uint32_t nid = find_support_nudo_near(world_pt);
        return open_edicion_cimentacion_dialog(ModoElementoCimentacionModal::Zapata, nid);
    }
    if (tool == "editar_encepado") {
        const std::uint32_t nid = find_support_nudo_near(world_pt);
        return open_edicion_cimentacion_dialog(ModoElementoCimentacionModal::Encepado, nid);
    }
    if (tool == "editar_viga_atado" || tool == "editar_viga_centradora") {
        return open_edicion_cimentacion_dialog(ModoElementoCimentacionModal::VigaCimentacion, 0);
    }
    if (tool == "editar" && obra_.solapa_activa() == model::SolapaActiva::Cimentacion) {
        const std::uint32_t nid = find_support_nudo_near(world_pt);
        for (const auto& e : last_foundation_model_.encepados) {
            if (nid != 0 && e.nudo_arranque_id == nid) {
                return open_edicion_cimentacion_dialog(ModoElementoCimentacionModal::Encepado, e.id);
            }
        }
        return open_edicion_cimentacion_dialog(ModoElementoCimentacionModal::Zapata, nid);
    }

    // Fase 15 (A-040 / A-041): Selección en lienzo 3D de Pilares H.A., Vigas/Pórticos H.A., Uniones Metálicas y Cursor de Barras
    if (tool == "pilares_armaduras") {
        const std::uint32_t bid = find_barra_near(1.0);
        return open_editor_pilar_hormigon_dialog(bid, 0);
    }
    if (tool == "pv_ed_editar_todos_portico") {
        const std::uint32_t bid = find_barra_near(1.0);
        return open_editor_viga_hormigon_dialog(bid, 0);
    }
    if (tool == "ued_editar" || tool == "ued_nueva" || tool == "uaut_consulta_uniones") {
        const std::uint32_t nid = find_nudo_near(1.0);
        return open_editor_union_metalica_dialog(nid);
    }
    if (tool == "mar3dbarra_esfuerzos_en_posicion" || tool == "Calculo_CursorEsfuerzosBarra") {
        const std::uint32_t bid = find_barra_near(1.2);
        if (bid != 0) {
            const auto* b = obra_.find_barra(bid);
            const auto* ni = b ? obra_.find_nudo(b->nudo_inicial_id) : nullptr;
            const auto* nf = b ? obra_.find_nudo(b->nudo_final_id) : nullptr;
            if (ni && nf) {
                const core::Vec3d ab = nf->pos - ni->pos;
                const double len = ab.norm();
                const double t = (len > 1e-9) ? std::clamp((world_pt - ni->pos).dot(ab) / (len * len), 0.0, 1.0) : 0.5;
                return query_bar_cursor_at_abscissa(bid, t * len).has_value();
            }
        }
        return false;
    }

    // -------------------------------------------------------------------------
    // Fase 16 (A-043): Herramientas CAD Interactivas de Acotación 3D, Transformaciones
    // Múltiples (Mover, Copiar, Girar, Simetría), Pilares/Vigas Directas, Piezas/Agrupaciones,
    // Operaciones en Láminas/Paños y Selección de Nudo de Control Pushover / Fuego / Diafragmas
    // -------------------------------------------------------------------------
    if (tool == "Planos_Cotas_Anadir") {
        if (!drawing_state_.has_step1_point) {
            drawing_state_.has_step1_point = true;
            drawing_state_.step1_world_pos = world_pt;
            status_bar_text_ = "Añadir cota 3D: punto inicial fijado. Haga clic en el punto final.";
            return true;
        } else {
            if ((world_pt - drawing_state_.step1_world_pos).norm() < 1e-4) {
                status_bar_text_ = "Añadir cota 3D: el punto final debe ser distinto del punto inicial.";
                return false;
            }
            const auto dim_id = dimensions_.add_dimension(
                drawing_state_.step1_world_pos,
                world_pt,
                0.50,
                {0.0, 0.0, 1.0},
                obra_.datos_generales().sistema_unidades);
            drawing_state_.has_step1_point = false;
            drawing_state_.rubber_band_length_m = 0.0;
            const auto* d = dimensions_.find_dimension(dim_id);
            status_bar_text_ = "Cota 3D #" + std::to_string(dim_id) + " añadida: " +
                               (d ? d->formatted_text : "");
            return true;
        }
    }

    if (tool == "Planos_Cotas_Borrar") {
        std::uint32_t best_dim_id = 0;
        double best_d = 1.50;
        for (const auto& d : dimensions_.dimensions()) {
            const double dist = (d.text_position - world_pt).norm();
            if (dist <= best_d) {
                best_d = dist;
                best_dim_id = d.id;
            }
        }
        if (best_dim_id == 0 && !dimensions_.dimensions().empty()) {
            best_dim_id = dimensions_.dimensions().back().id;
        }
        if (best_dim_id != 0 && dimensions_.remove_dimension(best_dim_id)) {
            status_bar_text_ = "Cota 3D #" + std::to_string(best_dim_id) + " eliminada.";
            return true;
        }
        status_bar_text_ = "Planos_Cotas_Borrar: no hay cotas 3D cercanas para borrar.";
        return false;
    }

    if (tool == "pilares_nuevo_top" || tool == "pilares_nuevo") {
        push_obra_undo_snapshot("Nuevo Pilar H.A. en (" + FormatDoubleCompact(world_pt.x) + "," + FormatDoubleCompact(world_pt.y) + ")");
        const double z0 = 0.0;
        const double z1 = (!obra_.estructura().niveles.empty() && obra_.estructura().niveles.back().cota_z_m > 0.5)
                              ? obra_.estructura().niveles.back().cota_z_m
                              : 3.0;
        const std::uint32_t n0 = find_or_create_nudo_at({world_pt.x, world_pt.y, z0}, 1e-3);
        if (auto* nm = obra_.find_nudo_mut(n0); nm && nm->vinc_ext == model::VinculacionExterior::Libre) {
            nm->vinc_ext = model::VinculacionExterior::Empotrado;
        }
        const std::uint32_t n1 = find_or_create_nudo_at({world_pt.x, world_pt.y, z1}, 1e-3);
        const std::uint32_t bid = obra_.add_barra(n0, n1, "RECT 30x30", obra_.datos_generales().hormigon_pilares);
        if (auto* b = obra_.find_barra_mut(bid)) {
            b->tipo_estructural = model::TipoBarraEstructural::ColumnaPilar;
        }
        model::PilarEstructural pil{};
        pil.referencia = "P" + std::to_string(obra_.estructura().pilares.size() + 1);
        pil.pos_planta_xy = {world_pt.x, world_pt.y};
        model::TramoPilarPlanta tr{};
        tr.nivel_inferior_id = 0;
        tr.nivel_superior_id = 1;
        tr.cota_inf_m = z0;
        tr.cota_sup_m = z1;
        tr.ancho_x_m = 0.30;
        tr.ancho_y_m = 0.30;
        tr.barra_3d_id = bid;
        pil.tramos.push_back(tr);
        obra_.add_pilar_estructural(pil, false);
        picker_.rebuild_index(obra_, build_category_filter());
        status_bar_text_ = "Pilar H.A. " + pil.referencia + " (Barra B" + std::to_string(bid) +
                           ", 30x30 cm, Z=" + FormatDoubleCompact(z0) + ".." + FormatDoubleCompact(z1) + " m) creado.";
        return true;
    }

    if (tool == "pv_ed_nuevo_portico_top" || tool == "pv_ed_nuevo_portico") {
        const std::uint32_t nid = find_or_create_nudo_at(world_pt, 1e-3);
        const auto* n_obj = obra_.find_nudo(nid);
        const core::Vec3d n_pos = n_obj ? n_obj->pos : world_pt;
        if (!drawing_state_.has_step1_point) {
            drawing_state_.has_step1_point = true;
            drawing_state_.step1_nudo_id = nid;
            drawing_state_.step1_world_pos = n_pos;
            status_bar_text_ = "Nueva Viga H.A.: nudo inicial N" + std::to_string(nid) + " fijado. Indique nudo final.";
            return true;
        } else {
            if (nid == drawing_state_.step1_nudo_id) {
                return false;
            }
            push_obra_undo_snapshot("Nueva Viga H.A.");
            const std::uint32_t bid = obra_.add_barra(
                drawing_state_.step1_nudo_id, nid, "RECT 30x50", obra_.datos_generales().hormigon_vigas);
            if (auto* b = obra_.find_barra_mut(bid)) {
                b->tipo_estructural = model::TipoBarraEstructural::Viga;
            }
            model::PorticoVigasEstructural port{};
            port.referencia = "Pórtico " + std::to_string(obra_.estructura().porticos_vigas.size() + 1);
            model::VanoVigaHormigon vano{};
            vano.id = 1;
            vano.referencia = "V-" + std::to_string(100 + obra_.estructura().porticos_vigas.size() + 1);
            vano.barra_3d_id = bid;
            vano.ancho_alma_b_m = 0.30;
            vano.canto_total_h_m = 0.50;
            port.vanos.push_back(vano);
            obra_.add_portico_vigas(port);
            drawing_state_.has_step1_point = false;
            drawing_state_.step1_nudo_id = 0;
            drawing_state_.rubber_band_length_m = 0.0;
            picker_.rebuild_index(obra_, build_category_filter());
            status_bar_text_ = "Viga H.A. " + vano.referencia + " (Barra B" + std::to_string(bid) + ", 30x50 cm) creada.";
            return true;
        }
    }

    if (tool == "movimiento_multiple") {
        if (!drawing_state_.has_step1_point) {
            drawing_state_.has_step1_point = true;
            drawing_state_.step1_world_pos = world_pt;
            status_bar_text_ = "Mover elementos: punto base fijado. Indique punto destino de traslación.";
            return true;
        } else {
            const core::Vec3d delta = world_pt - drawing_state_.step1_world_pos;
            drawing_state_.has_step1_point = false;
            drawing_state_.rubber_band_length_m = 0.0;
            if (delta.norm() < 1e-5) return false;
            push_obra_undo_snapshot("Mover elementos 3D");
            for (auto& n : obra_.estructura_mut().nudos) {
                n.pos = n.pos + delta;
            }
            for (auto& l : obra_.estructura_mut().laminas) {
                for (auto& v : l.vertices) v = v + delta;
            }
            for (auto& p : obra_.estructura_mut().panyos) {
                for (auto& v : p.vertices) v = v + delta;
            }
            picker_.rebuild_index(obra_, build_category_filter());
            status_bar_text_ = "Elementos trasladados Δ = (" + FormatDoubleCompact(delta.x) + ", " +
                               FormatDoubleCompact(delta.y) + ", " + FormatDoubleCompact(delta.z) + ") m.";
            return true;
        }
    }

    if (tool == "copia_multiple") {
        if (!drawing_state_.has_step1_point) {
            drawing_state_.has_step1_point = true;
            drawing_state_.step1_world_pos = world_pt;
            status_bar_text_ = "Copiar elementos: punto base fijado. Indique punto destino para duplicar.";
            return true;
        } else {
            const core::Vec3d delta = world_pt - drawing_state_.step1_world_pos;
            drawing_state_.has_step1_point = false;
            drawing_state_.rubber_band_length_m = 0.0;
            if (delta.norm() < 1e-4) return false;
            push_obra_undo_snapshot("Copiar elementos 3D");
            const auto orig_nudos = obra_.estructura().nudos;
            const auto orig_barras = obra_.estructura().barras;
            std::unordered_map<std::uint32_t, std::uint32_t> nudo_map;
            for (const auto& n : orig_nudos) {
                const std::uint32_t new_nid = find_or_create_nudo_at(n.pos + delta, 1e-3);
                if (auto* nm = obra_.find_nudo_mut(new_nid)) {
                    nm->vinc_ext = n.vinc_ext;
                    nm->vinc_ext_datos = n.vinc_ext_datos;
                }
                nudo_map[n.id] = new_nid;
            }
            std::size_t copied_bars = 0;
            for (const auto& b : orig_barras) {
                const auto it_i = nudo_map.find(b.nudo_inicial_id);
                const auto it_f = nudo_map.find(b.nudo_final_id);
                if (it_i != nudo_map.end() && it_f != nudo_map.end() && it_i->second != it_f->second) {
                    const std::uint32_t nbid = obra_.add_barra(it_i->second, it_f->second, b.perfil, b.material);
                    if (auto* bm = obra_.find_barra_mut(nbid)) {
                        bm->tipo_estructural = b.tipo_estructural;
                    }
                    ++copied_bars;
                }
            }
            picker_.rebuild_index(obra_, build_category_filter());
            status_bar_text_ = "Copia múltiple completada: " + std::to_string(copied_bars) +
                               " barras duplicadas con Δ = (" + FormatDoubleCompact(delta.x) + ", " +
                               FormatDoubleCompact(delta.y) + ", " + FormatDoubleCompact(delta.z) + ") m.";
            return copied_bars > 0;
        }
    }

    if (tool == "giro_multiple_plano_xy" || tool == "giro_multiple" || tool == "giro_multiple_3_ptos") {
        if (!drawing_state_.has_step1_point) {
            drawing_state_.has_step1_point = true;
            drawing_state_.step1_world_pos = world_pt;
            status_bar_text_ = "Girar elementos en plano XY: centro de giro fijado. Haga clic para aplicar giro (90° o dirección).";
            return true;
        } else {
            const core::Vec3d center = drawing_state_.step1_world_pos;
            const core::Vec3d dir = world_pt - center;
            const double angle_rad = (std::hypot(dir.x, dir.y) > 1e-4)
                                         ? std::atan2(dir.y, dir.x)
                                         : (core::kPi * 0.5);
            const double c = std::cos(angle_rad);
            const double s = std::sin(angle_rad);
            drawing_state_.has_step1_point = false;
            drawing_state_.rubber_band_length_m = 0.0;
            push_obra_undo_snapshot("Girar elementos en plano XY");
            auto rot_pt = [&](core::Vec3d& p) {
                const double dx = p.x - center.x;
                const double dy = p.y - center.y;
                p.x = center.x + dx * c - dy * s;
                p.y = center.y + dx * s + dy * c;
            };
            for (auto& n : obra_.estructura_mut().nudos) rot_pt(n.pos);
            for (auto& l : obra_.estructura_mut().laminas) {
                for (auto& v : l.vertices) rot_pt(v);
            }
            for (auto& p : obra_.estructura_mut().panyos) {
                for (auto& v : p.vertices) rot_pt(v);
            }
            picker_.rebuild_index(obra_, build_category_filter());
            status_bar_text_ = "Elementos girados " + FormatDoubleCompact(angle_rad * 180.0 / core::kPi, 1) +
                               "° alrededor de (" + FormatDoubleCompact(center.x) + ", " + FormatDoubleCompact(center.y) + ").";
            return true;
        }
    }

    if (tool == "simetria_multiple_plano_xy" || tool == "simetria_multiple") {
        if (!drawing_state_.has_step1_point) {
            drawing_state_.has_step1_point = true;
            drawing_state_.step1_world_pos = world_pt;
            status_bar_text_ = "Simetría de elementos: primer punto del eje de simetría fijado. Indique segundo punto.";
            return true;
        } else {
            const core::Vec3d p0 = drawing_state_.step1_world_pos;
            core::Vec3d axis = world_pt - p0;
            axis.z = 0.0;
            if (axis.norm() < 1e-4) axis = {0.0, 1.0, 0.0};
            else axis = axis.normalized();
            drawing_state_.has_step1_point = false;
            drawing_state_.rubber_band_length_m = 0.0;
            push_obra_undo_snapshot("Simetría de elementos 3D");
            auto reflect_pt = [&](const core::Vec3d& p) -> core::Vec3d {
                const core::Vec3d v{p.x - p0.x, p.y - p0.y, 0.0};
                const core::Vec3d proj = axis * v.dot(axis);
                const core::Vec3d perp = v - proj;
                return {p0.x + proj.x - perp.x, p0.y + proj.y - perp.y, p.z};
            };
            const auto orig_nudos = obra_.estructura().nudos;
            const auto orig_barras = obra_.estructura().barras;
            std::unordered_map<std::uint32_t, std::uint32_t> nudo_map;
            for (const auto& n : orig_nudos) {
                const std::uint32_t new_nid = find_or_create_nudo_at(reflect_pt(n.pos), 1e-3);
                if (auto* nm = obra_.find_nudo_mut(new_nid)) {
                    nm->vinc_ext = n.vinc_ext;
                    nm->vinc_ext_datos = n.vinc_ext_datos;
                }
                nudo_map[n.id] = new_nid;
            }
            std::size_t mirrored_bars = 0;
            for (const auto& b : orig_barras) {
                const auto it_i = nudo_map.find(b.nudo_inicial_id);
                const auto it_f = nudo_map.find(b.nudo_final_id);
                if (it_i != nudo_map.end() && it_f != nudo_map.end() && it_i->second != it_f->second) {
                    obra_.add_barra(it_i->second, it_f->second, b.perfil, b.material);
                    ++mirrored_bars;
                }
            }
            picker_.rebuild_index(obra_, build_category_filter());
            status_bar_text_ = "Simetría completada: " + std::to_string(mirrored_bars) + " barras reflejadas.";
            return mirrored_bars > 0;
        }
    }

    if (tool == "Barra_CrearPieza" || tool == "Barra_Agrupar" || tool == "Barra_Crear_grupo_flecha" ||
        tool == "Barra_EmparejarArriostramientos") {
        const std::uint32_t bid = find_barra_near(0.85);
        if (bid == 0) {
            status_bar_text_ = tool + ": haga clic sobre una barra.";
            return false;
        }
        if (!drawing_state_.has_step1_point) {
            drawing_state_.has_step1_point = true;
            drawing_state_.step1_nudo_id = bid; // Reutilizamos step1_nudo_id para guardar la 1.ª barra
            status_bar_text_ = tool + ": primera barra B" + std::to_string(bid) +
                               " seleccionada. Haga clic sobre la segunda barra.";
            return true;
        } else {
            const std::uint32_t b1 = drawing_state_.step1_nudo_id;
            drawing_state_.has_step1_point = false;
            drawing_state_.step1_nudo_id = 0;
            push_obra_undo_snapshot(tool);
            if (tool == "Barra_CrearPieza") {
                const auto pid = obra_.crear_pieza((b1 == bid) ? std::vector<std::uint32_t>{b1}
                                                               : std::vector<std::uint32_t>{b1, bid});
                status_bar_text_ = "Pieza estructural #" + std::to_string(pid) + " creada.";
                return pid != 0;
            }
            if (tool == "Barra_Agrupar") {
                const auto gid = obra_.agrupar_barras((b1 == bid) ? std::vector<std::uint32_t>{b1}
                                                                  : std::vector<std::uint32_t>{b1, bid});
                status_bar_text_ = "Agrupación de barras #" + std::to_string(gid) + " creada.";
                return gid != 0;
            }
            if (tool == "Barra_Crear_grupo_flecha") {
                const auto fid = obra_.crear_grupo_flecha((b1 == bid) ? std::vector<std::uint32_t>{b1}
                                                                      : std::vector<std::uint32_t>{b1, bid});
                status_bar_text_ = "Grupo de flecha #" + std::to_string(fid) + " creado.";
                return fid != 0;
            }
            if (tool == "Barra_EmparejarArriostramientos" && b1 != bid) {
                const auto rec = obra_.emparejar_tirantes_recuadro(b1, bid, 0.20);
                status_bar_text_ = "Pareja de arriostramiento / tirantes #" + std::to_string(rec.id) + " creada.";
                return rec.id != 0;
            }
            return false;
        }
    }

    if (tool == "Barra_Desagrupar") {
        const std::uint32_t bid = find_barra_near(0.85);
        if (bid != 0) {
            if (const auto* b = obra_.find_barra(bid); b && b->agrupacion_id != 0) {
                push_obra_undo_snapshot("Desagrupar barra");
                const std::uint32_t ag_id = b->agrupacion_id;
                obra_.desagrupar_barras(ag_id);
                status_bar_text_ = "Agrupación #" + std::to_string(ag_id) + " desagrupada.";
                return true;
            }
        }
        return false;
    }

    if (tool == "Barra_mover_extremo") {
        if (!drawing_state_.has_step1_point) {
            const std::uint32_t bid = find_barra_near(0.85);
            if (bid == 0) return false;
            drawing_state_.has_step1_point = true;
            drawing_state_.step1_nudo_id = bid;
            drawing_state_.step1_world_pos = world_pt;
            status_bar_text_ = "Mover extremo de Barra B" + std::to_string(bid) + ": haga clic en la nueva posición del extremo.";
            return true;
        } else {
            const std::uint32_t bid = drawing_state_.step1_nudo_id;
            const auto* b = obra_.find_barra(bid);
            if (!b) return false;
            const auto* ni = obra_.find_nudo(b->nudo_inicial_id);
            const auto* nf = obra_.find_nudo(b->nudo_final_id);
            const bool move_ini = (ni && nf)
                                      ? ((drawing_state_.step1_world_pos - ni->pos).norm() <= (drawing_state_.step1_world_pos - nf->pos).norm())
                                      : true;
            push_obra_undo_snapshot("Mover extremo de barra");
            const std::uint32_t new_nid = find_or_create_nudo_at(world_pt, 1e-3);
            drawing_state_.has_step1_point = false;
            drawing_state_.step1_nudo_id = 0;
            const bool ok = obra_.move_extremo_barra(bid, move_ini, new_nid);
            picker_.rebuild_index(obra_, build_category_filter());
            status_bar_text_ = "Barra B" + std::to_string(bid) + ": extremo conectado a N" + std::to_string(new_nid) + ".";
            return ok;
        }
    }

    if (tool == "Barra_Receptor_Informacion" || tool == "Obra_Buscar" || tool == "Obra_Referencia" ||
        tool == "informacion") {
        const std::uint32_t bid = find_barra_near(1.0);
        if (bid != 0) {
            if (const auto* b = obra_.find_barra(bid)) {
                std::ostringstream oss;
                oss << std::fixed << std::setprecision(2)
                    << "Información Barra B" << b->id << ": Perfil=" << b->perfil
                    << " | Material=" << b->material
                    << " | Nudos N" << b->nudo_inicial_id << "->N" << b->nudo_final_id
                    << " | L=" << obra_.longitud_barra_m(b->id) << " m";
                status_bar_text_ = oss.str();
                return true;
            }
        }
        const std::uint32_t nid = find_nudo_near(1.0);
        if (nid != 0) {
            if (const auto* n = obra_.find_nudo(nid)) {
                std::ostringstream oss;
                oss << std::fixed << std::setprecision(2)
                    << "Información Nudo N" << n->id << ": (" << n->pos.x << ", " << n->pos.y << ", " << n->pos.z << ") m";
                status_bar_text_ = oss.str();
                return true;
            }
        }
        return false;
    }

    if (tool == "lamef_mover_nudos") {
        if (!drawing_state_.has_step1_point) {
            const std::uint32_t lid = find_lamina_near(3.0);
            if (lid == 0) {
                status_bar_text_ = "Mover lámina: haga clic sobre una lámina MEF.";
                return false;
            }
            drawing_state_.has_step1_point = true;
            drawing_state_.step1_nudo_id = lid;
            drawing_state_.step1_world_pos = world_pt;
            status_bar_text_ = "Mover Lámina L" + std::to_string(lid) + ": punto base fijado. Indique posición destino.";
            return true;
        } else {
            const std::uint32_t lid = drawing_state_.step1_nudo_id;
            const core::Vec3d delta = world_pt - drawing_state_.step1_world_pos;
            drawing_state_.has_step1_point = false;
            drawing_state_.step1_nudo_id = 0;
            drawing_state_.rubber_band_length_m = 0.0;
            if (delta.norm_sq() < 1e-10) return false;
            push_obra_undo_snapshot("Mover lámina MEF");
            const bool ok = obra_.move_lamina(lid, delta);
            status_bar_text_ = "Lámina L" + std::to_string(lid) + " desplazada.";
            return ok;
        }
    }

    if (tool == "lamef_unir") {
        const std::uint32_t lid = find_lamina_near(3.0);
        if (lid == 0) return false;
        if (!drawing_state_.has_step1_point) {
            drawing_state_.has_step1_point = true;
            drawing_state_.step1_nudo_id = lid;
            status_bar_text_ = "Unir láminas: primera lámina L" + std::to_string(lid) + " seleccionada. Seleccione segunda lámina coplanar.";
            return true;
        } else {
            const std::uint32_t l1 = drawing_state_.step1_nudo_id;
            drawing_state_.has_step1_point = false;
            drawing_state_.step1_nudo_id = 0;
            if (l1 == lid) return false;
            push_obra_undo_snapshot("Unir láminas MEF");
            const auto merged_id = obra_.unir_laminas(l1, lid);
            status_bar_text_ = "Láminas L" + std::to_string(l1) + " y L" + std::to_string(lid) +
                               " unidas en L" + std::to_string(merged_id) + ".";
            return merged_id != 0;
        }
    }

    if (tool == "lamef_dividir" || tool == "lamef_invertir_eje_z" || tool == "lamef_discretizacion" ||
        tool == "lamef_desc_seccion" || tool == "lamef_material" || tool == "lamef_enrase" ||
        tool == "lamef_vinc_int_aristas" || tool == "lamef_vinc_ext_aristas" ||
        tool == "lamef_bandas_integracion" || tool == "lamef_edfrig" ||
        tool == "lamef_ed_angulo_giro_ejes_lamina" || tool == "lamef_set_arista_define_eje_x") {
        const std::uint32_t lid = find_lamina_near(3.0);
        if (lid == 0) return false;
        if (tool == "lamef_dividir") {
            push_obra_undo_snapshot(tool);
            const auto* l = obra_.find_lamina(lid);
            if (l && l->vertices.size() >= 4) {
                const auto pair_ids = obra_.dividir_lamina(lid, 0, 2);
                status_bar_text_ = "Lámina L" + std::to_string(lid) + " dividida en L" +
                                   std::to_string(pair_ids.first) + " y L" + std::to_string(pair_ids.second) + ".";
                return pair_ids.first != 0;
            }
        }
        if (tool == "lamef_invertir_eje_z") {
            push_obra_undo_snapshot(tool);
            if (auto* lm = obra_.find_lamina_mut(lid)) {
                std::reverse(lm->vertices.begin(), lm->vertices.end());
                lm->invertir_eje_z = !lm->invertir_eje_z;
                status_bar_text_ = "Lámina L" + std::to_string(lid) + ": sentido del eje local Z invertido.";
                return true;
            }
        }
        return open_propiedades_lamina_mef_dialog(lid);
    }

    if (tool == "mover_panyo") {
        if (!drawing_state_.has_step1_point) {
            const std::uint32_t pid = find_panyo_near(3.0);
            if (pid == 0) {
                status_bar_text_ = "mover_panyo: haga clic sobre un paño existente.";
                return false;
            }
            drawing_state_.has_step1_point = true;
            drawing_state_.pending_panyo_id = pid;
            drawing_state_.step1_world_pos = world_pt;
            status_bar_text_ = "Mover Paño P" + std::to_string(pid) + ": punto base fijado. Indique posición destino.";
            return true;
        } else {
            const std::uint32_t pid = drawing_state_.pending_panyo_id;
            const core::Vec3d delta = world_pt - drawing_state_.step1_world_pos;
            drawing_state_.has_step1_point = false;
            drawing_state_.pending_panyo_id = 0;
            drawing_state_.rubber_band_length_m = 0.0;
            if (delta.norm_sq() < 1e-10) return false;
            push_obra_undo_snapshot("Mover paño 3D");
            const bool ok = obra_.move_panyo(pid, delta);
            if (ok) {
                obra_.actualizar_reparto_cargas_panyos_a_barras();
                status_bar_text_ = "Paño P" + std::to_string(pid) + " movido Δ = (" +
                                   FormatDoubleCompact(delta.x) + ", " + FormatDoubleCompact(delta.y) + ", " +
                                   FormatDoubleCompact(delta.z) + ") m y reparto actualizado.";
            }
            return ok;
        }
    }

    if (tool == "copiar_superficies_carga") {
        if (!drawing_state_.has_step1_point) {
            const std::uint32_t src_pid = find_panyo_near(3.0);
            if (src_pid == 0) {
                status_bar_text_ = "copiar_superficies_carga: haga clic sobre el paño origen con cargas superficiales.";
                return false;
            }
            bool has_loads = false;
            for (const auto& cs : obra_.estructura().cargas_superficiales) {
                if (cs.panyo_id == src_pid) { has_loads = true; break; }
            }
            if (!has_loads) {
                status_bar_text_ = "El Paño P" + std::to_string(src_pid) + " no contiene cargas superficiales para copiar.";
                return false;
            }
            drawing_state_.has_step1_point = true;
            drawing_state_.pending_panyo_id = src_pid;
            drawing_state_.step1_world_pos = world_pt;
            status_bar_text_ = "Copiar cargas superficiales desde Paño P" + std::to_string(src_pid) +
                               ": haga clic en el paño destino o posición desplazada.";
            return true;
        } else {
            const std::uint32_t src_pid = drawing_state_.pending_panyo_id;
            const core::Vec3d base_pt = drawing_state_.step1_world_pos;
            drawing_state_.has_step1_point = false;
            drawing_state_.pending_panyo_id = 0;
            drawing_state_.rubber_band_length_m = 0.0;

            std::uint32_t dst_pid = find_panyo_near(3.0);
            if (dst_pid == 0) dst_pid = src_pid;
            const core::Vec3d delta = (dst_pid == src_pid) ? (world_pt - base_pt) : core::Vec3d{0.0, 0.0, 0.0};

            std::vector<std::uint32_t> src_load_ids;
            for (const auto& cs : obra_.estructura().cargas_superficiales) {
                if (cs.panyo_id == src_pid) {
                    src_load_ids.push_back(cs.id);
                }
            }
            if (src_load_ids.empty()) return false;

            push_obra_undo_snapshot("Copiar superficies de carga");
            std::size_t copied = 0;
            for (std::uint32_t cid : src_load_ids) {
                if (obra_.copiar_carga_superficial_panyo(cid, dst_pid, delta) != 0) {
                    ++copied;
                }
            }
            obra_.actualizar_reparto_cargas_panyos_a_barras();
            status_bar_text_ = "Copiadas " + std::to_string(copied) + " carga(s) superficial(es) desde P" +
                               std::to_string(src_pid) + " a P" + std::to_string(dst_pid) + " y reparto actualizado.";
            return copied > 0;
        }
    }

    if (tool == "mover_superficie_carga") {
        if (!drawing_state_.has_step1_point) {
            const std::uint32_t src_pid = find_panyo_near(3.0);
            if (src_pid == 0) {
                status_bar_text_ = "mover_superficie_carga: haga clic sobre un paño con cargas superficiales.";
                return false;
            }
            bool has_loads = false;
            for (const auto& cs : obra_.estructura().cargas_superficiales) {
                if (cs.panyo_id == src_pid) { has_loads = true; break; }
            }
            if (!has_loads) {
                status_bar_text_ = "El Paño P" + std::to_string(src_pid) + " no contiene cargas superficiales para mover.";
                return false;
            }
            drawing_state_.has_step1_point = true;
            drawing_state_.pending_panyo_id = src_pid;
            drawing_state_.step1_world_pos = world_pt;
            status_bar_text_ = "Mover superficie de carga de Paño P" + std::to_string(src_pid) +
                               ": indique nuevo punto o paño destino.";
            return true;
        } else {
            const std::uint32_t src_pid = drawing_state_.pending_panyo_id;
            const core::Vec3d delta = world_pt - drawing_state_.step1_world_pos;
            drawing_state_.has_step1_point = false;
            drawing_state_.pending_panyo_id = 0;
            drawing_state_.rubber_band_length_m = 0.0;

            const std::uint32_t dst_pid = find_panyo_near(3.0);
            push_obra_undo_snapshot("Mover superficie de carga");
            std::size_t moved = 0;
            for (auto& cs : obra_.estructura_mut().cargas_superficiales) {
                if (cs.panyo_id == src_pid) {
                    if (dst_pid != 0 && dst_pid != src_pid) {
                        cs.panyo_id = dst_pid;
                    }
                    obra_.mover_carga_superficial_panyo(cs.id, delta);
                    ++moved;
                }
            }
            if (moved > 0) {
                obra_.actualizar_reparto_cargas_panyos_a_barras();
                status_bar_text_ = "Movidas " + std::to_string(moved) + " superficie(s) de carga (Δ = " +
                                   FormatDoubleCompact(delta.x) + ", " + FormatDoubleCompact(delta.y) + ", " +
                                   FormatDoubleCompact(delta.z) + " m) y reparto actualizado.";
                return true;
            }
            return false;
        }
    }

    if (tool == "activar_desactivar_cargas_superf_barra") {
        const std::uint32_t bid = find_barra_near(0.95);
        if (bid == 0) {
            status_bar_text_ = "activar_desactivar_cargas_superf_barra: haga clic sobre una barra interior o de borde de un paño.";
            return false;
        }
        const auto* b_ptr = obra_.find_barra(bid);
        if (!b_ptr) return false;

        push_obra_undo_snapshot("Activar/desactivar reparto superficial en barra");
        std::size_t toggled_panels = 0;
        bool now_active = false;
        for (const auto& pan : obra_.estructura().panyos) {
            model::Panyo3d probe = pan;
            probe.barras_excluidas_reparto.clear();
            probe.barras_activas_reparto.clear();
            probe.tipo_reparto = model::TipoRepartoPanyo::BidireccionalIsotropo;
            if (model::PanelLoadDistributionEngine::es_barra_candidata_portante_en_panyo(
                    probe, *b_ptr, obra_.estructura().nudos, 0.25)) {
                obra_.activar_desactivar_carga_superficial_barra(pan.id, bid);
                now_active = !obra_.es_barra_excluida_en_algun_panyo(bid);
                ++toggled_panels;
            }
        }
        if (toggled_panels == 0 && !obra_.estructura().panyos.empty()) {
            const std::uint32_t pid = obra_.estructura().panyos.front().id;
            obra_.activar_desactivar_carga_superficial_barra(pid, bid);
            now_active = !obra_.es_barra_excluida_en_algun_panyo(bid);
            toggled_panels = 1;
        }
        if (toggled_panels > 0) {
            obra_.actualizar_reparto_cargas_panyos_a_barras();
            status_bar_text_ = "Barra B" + std::to_string(bid) + ": reparto tributario de cargas superficiales " +
                               (now_active ? "ACTIVADO" : "EXCLUIDO") + " en " +
                               std::to_string(toggled_panels) + " paño(s).";
            return true;
        }
        return false;
    }

    if (tool == "dividir_panyo" || tool == "seleccionar_direcc_panyo" || tool == "editar_panyo") {
        const std::uint32_t pid = find_panyo_near(3.0);
        if (pid == 0) return false;
        if (tool == "dividir_panyo") {
            const auto* p = obra_.find_panyo(pid);
            if (p && p->vertices.size() >= 4) {
                push_obra_undo_snapshot(tool);
                const auto pair_ids = obra_.dividir_panyo(pid, 0, p->vertices.size() / 2);
                status_bar_text_ = "Paño P" + std::to_string(pid) + " dividido en P" +
                                   std::to_string(pair_ids.first) + " y P" + std::to_string(pair_ids.second) + ".";
                return pair_ids.first != 0;
            }
            return false;
        }
        if (tool == "seleccionar_direcc_panyo") {
            if (const auto* pm = obra_.find_panyo(pid); pm && pm->vertices.size() >= 3) {
                push_obra_undo_snapshot(tool);
                // Encontrar si el clic fue próximo a una arista concreta; si es cerca del centro, rotar 90° en el plano
                std::size_t best_e = 0;
                double best_d = 1e18;
                for (std::size_t e = 0; e < pm->vertices.size(); ++e) {
                    const auto& va = pm->vertices[e];
                    const auto& vb = pm->vertices[(e + 1) % pm->vertices.size()];
                    const core::Vec3d ab = vb - va;
                    const double lsq = ab.norm_sq();
                    const double t = (lsq > 1e-12) ? std::clamp((world_pt - va).dot(ab) / lsq, 0.0, 1.0) : 0.0;
                    const double d = (world_pt - (va + ab * t)).norm();
                    if (d < best_d) {
                        best_d = d;
                        best_e = e;
                    }
                }
                if (best_d <= 0.45) {
                    obra_.set_direccion_reparto_por_arista_panyo(pid, best_e);
                } else {
                    const auto axes = model::ShellElementEngine::calcular_ejes_locales_lamina(pm->vertices);
                    const core::Vec3d next_dir = axes.w.cross(pm->direccion_reparto).normalized();
                    obra_.set_direccion_reparto_panyo(pid, next_dir);
                }
                obra_.actualizar_reparto_cargas_panyos_a_barras();
                drawing_state_.awaiting_panyo_dir_reparto = true;
                drawing_state_.pending_panyo_id = pid;
                status_bar_text_ = "Paño P" + std::to_string(pid) +
                                   ": dirección de reparto actualizada (haga clic en una arista/barra para alinear exactamente o Enter para confirmar).";
                return true;
            }
        }
        return open_panyo_dialog_for_active_receptor(pid);
    }

    if (tool == "Obra_GenerarNudosYBarras") {
        push_obra_undo_snapshot("Generar nudos y dividir barras en cruces");
        const auto creados = obra_.generar_nudos_y_dividir_barras_en_cruces(1e-3);
        picker_.rebuild_index(obra_, build_category_filter());
        status_bar_text_ = "Generación en cruces: " + std::to_string(creados) + " nudos de intersección generados.";
        return true;
    }

    if (tool == "PO_SelNuCtrl") {
        const std::uint32_t nid = find_nudo_near(1.0);
        if (nid != 0) {
            dlg_pushover_capacidad_.set_nudo_control_id(nid);
            return open_pushover_capacidad_dialog();
        }
        return false;
    }

    if (tool == "PO_comp_rotulas" || tool == "Barra_rotulas_plasticas" ||
        tool == "PO_rotulas" || tool == "PO_asignar_rotulas") {
        const std::uint32_t bid = find_barra_near(1.0);
        if (bid != 0 && !is_entity_selected(cad::EntityKind::Barra, bid)) {
            selected_entities_.push_back({cad::EntityKind::Barra, bid, world_pt, 0.0, 0.0});
        }
        return open_cuadros_tirantes_rotulas_dialog(1);
    }

    if (tool == "Barra_Tirantes") {
        const std::uint32_t bid = find_barra_near(1.0);
        if (bid != 0 && !is_entity_selected(cad::EntityKind::Barra, bid)) {
            selected_entities_.push_back({cad::EntityKind::Barra, bid, world_pt, 0.0, 0.0});
        }
        return open_cuadros_tirantes_rotulas_dialog(0);
    }

    if (tool == "Calculo_comprueba_elementos" || tool == "Calculo_comprobaciones_ELU") {
        const std::uint32_t bid = find_barra_near(1.0);
        return open_comprobacion_barra_detallada_dialog(bid);
    }

    if (tool == "Resistencia_Fuego_Datos_Comprobacion" ||
        tool == "Resistencia_Fuego_Exposicion_Caras" ||
        tool == "Resistencia_Fuego_Espesor_Revestimiento") {
        const std::uint32_t bid = find_barra_near(1.0);
        return open_resistencia_fuego_dialog(bid);
    }

    if (tool == "mod_ed_diafragma_nudo" || tool == "Nudo_Ligaduras") {
        const std::uint32_t nid = find_nudo_near(1.0);
        if (nid == 0) return false;
        if (!drawing_state_.has_step1_point) {
            drawing_state_.has_step1_point = true;
            drawing_state_.step1_nudo_id = nid;
            status_bar_text_ = "Ligadura / Diafragma: primer nudo N" + std::to_string(nid) + " seleccionado. Seleccione segundo nudo.";
            return true;
        } else {
            const std::uint32_t n1 = drawing_state_.step1_nudo_id;
            drawing_state_.has_step1_point = false;
            drawing_state_.step1_nudo_id = 0;
            if (n1 == nid) return false;
            push_obra_undo_snapshot("Crear ligadura de nudos");
            const auto lid = obra_.add_ligadura_nudos("Ligadura N" + std::to_string(n1) + "-N" + std::to_string(nid), {n1, nid}, true, true, false);
            dlg_diafragmas_y_ligaduras_.load_from_obra(obra_, {n1, nid}, (tool == "Nudo_Ligaduras") ? 1u : 0u);
            status_bar_text_ = "Ligadura #" + std::to_string(lid) + " creada entre N" + std::to_string(n1) + " y N" + std::to_string(nid) + ".";
            return lid != 0;
        }
    }

    // Fase 16 (A-045): Receptores de Límites de Cimentación, Igualar, Mover y Ángulo en Solapa Cimentación
    if (tool == "borrar_limite") {
        if (!obra_.cimentacion().limites.empty()) {
            push_obra_undo_snapshot("Borrar límite de cimentación");
            const auto id_borrado = obra_.cimentacion().limites.back().id;
            obra_.cimentacion_mut().limites.pop_back();
            apply_polygonal_limits_to_footings();
            status_bar_text_ = "Límite de cimentación L" + std::to_string(id_borrado) + " eliminado y zapatas restauradas.";
            return true;
        }
        return false;
    }

    if (tool == "igualar_elemento") {
        if (last_foundation_model_.zapatas.size() >= 2) {
            push_obra_undo_snapshot("Igualar zapatas de cimentación");
            const auto& master = last_foundation_model_.zapatas.front();
            for (std::size_t i = 1; i < last_foundation_model_.zapatas.size(); ++i) {
                last_foundation_model_.zapatas[i].ancho_x_m = master.ancho_x_m;
                last_foundation_model_.zapatas[i].ancho_y_m = master.ancho_y_m;
                last_foundation_model_.zapatas[i].canto_total_m = master.canto_total_m;
                last_foundation_model_.zapatas[i].parrilla_inferior = master.parrilla_inferior;
            }
            foundation::FoundationEngine::check_all_foundation(last_foundation_model_, obra_.datos_generales());
            status_bar_text_ = "Zapatas igualadas a " + master.referencia + " (" +
                               FormatDoubleCompact(master.ancho_x_m) + "x" + FormatDoubleCompact(master.ancho_y_m) + "x" +
                               FormatDoubleCompact(master.canto_total_m) + " m).";
            return true;
        }
        return false;
    }

    return false;
}

bool AppWindow::handle_viewport_left_click(int screen_x, int screen_y, int viewport_w, int viewport_h) {
    if (!obra_.abierta() || active_receptor_id_.empty()) {
        return false;
    }

    const auto snap = update_viewport_cursor(screen_x, screen_y, viewport_w, viewport_h);
    std::optional<cad::PickHit> picked = std::nullopt;
    if (const auto* av = mdi_manager_.active_view()) {
        const auto cat_filter = build_category_filter();
        picker_.rebuild_index(obra_, cat_filter);
        if (active_receptor_id_ == "lamef_borrar" || active_receptor_id_ == "Lamina_Borrar" ||
            active_receptor_id_ == "lamef_mover_nudos" || active_receptor_id_ == "lamef_unir" ||
            active_receptor_id_ == "nueva_carga_lamina" || active_receptor_id_ == "editar_carga_lamina" ||
            active_receptor_id_ == "borrar_cargas_laminas" || active_receptor_id_ == "editar_hipotesis_cargas_laminas" ||
            active_receptor_id_ == "activar_desactiva_pp_lamina") {
            picked = picker_.pick_lamina(obra_, screen_x, screen_y, av->camera, viewport_w, viewport_h, 16.0, cat_filter);
        } else if (!drawing_state_.awaiting_panyo_dir_reparto &&
                   (active_receptor_id_ == "borrar_panyo" || active_receptor_id_ == "Panyo_Borrar" ||
                    active_receptor_id_ == "editar_panyo" || active_receptor_id_ == "mover_panyo" ||
                    active_receptor_id_ == "dividir_panyo" || active_receptor_id_ == "seleccionar_direcc_panyo" ||
                    active_receptor_id_ == "nueva_superficie_carga" || active_receptor_id_ == "editar_superficie_carga" ||
                    active_receptor_id_ == "borrar_superficie_carga" || active_receptor_id_ == "Editar_hipotesis_superficie_carga" ||
                    active_receptor_id_ == "copiar_superficies_carga" || active_receptor_id_ == "mover_superficie_carga")) {
            picked = picker_.pick_panyo(obra_, screen_x, screen_y, av->camera, viewport_w, viewport_h, 16.0, cat_filter);
        } else {
            picked = picker_.pick_entity(obra_, screen_x, screen_y, av->camera, viewport_w, viewport_h, 14.0, cat_filter);
        }
    }
    return apply_world_point_to_active_receptor(snap.world_pos, picked);
}

bool AppWindow::create_panyo_from_closed_bar_contour(const core::Vec3d& interior_pt) {
    if (!obra_.abierta()) {
        return false;
    }
    core::Plane3d wp{{0.0, 0.0, 1.0}, -drawing_state_.cota_trabajo_actual_m};
    if (const auto* av = mdi_manager_.active_view()) {
        wp = av->work_plane;
    }
    const auto contour = obra_.detectar_contorno_cerrado_barras_en_punto(interior_pt, wp, 0.35);
    if (!contour.has_value() || contour->size() < 3) {
        return false;
    }
    push_obra_undo_snapshot("Crear Paño 3D desde recinto cerrado de barras");
    const auto pan_id = obra_.add_panyo(
        *contour,
        drawing_state_.active_panyo_dir_reparto,
        docking_.panel_capas().capa_activa_id);
    drawing_state_.polygon_vertices.clear();
    drawing_state_.snapped_to_first_polygon_vertex = false;
    drawing_state_.awaiting_panyo_dir_reparto = true;
    drawing_state_.pending_panyo_id = pan_id;
    status_bar_text_ = "Paño P" + std::to_string(pan_id) + " detectado automáticamente desde contorno cerrado de barras (" +
                       std::to_string(contour->size()) + " vértices). Indique dirección de reparto o Enter.";
    return pan_id != 0;
}

bool AppWindow::handle_viewport_double_click(int screen_x, int screen_y, int viewport_w, int viewport_h) {
    if (!obra_.abierta()) {
        return false;
    }
    if ((active_receptor_id_ == "lamef_nueva_lamina" || active_receptor_id_ == "Lamina_Nueva" ||
         active_receptor_id_ == "nuevo_panyo" || active_receptor_id_ == "Panyo_Nuevo" ||
         active_receptor_id_ == "crear_limite_por_puntos") &&
        drawing_state_.polygon_vertices.size() >= 3) {
        return close_active_polygon_receptor();
    }
    if ((active_receptor_id_ == "nuevo_panyo" || active_receptor_id_ == "Panyo_Nuevo") &&
        drawing_state_.polygon_vertices.empty() && viewport_w > 0 && viewport_h > 0) {
        const auto snap = update_viewport_cursor(screen_x, screen_y, viewport_w, viewport_h);
        if (create_panyo_from_closed_bar_contour(snap.world_pos)) {
            return true;
        }
    }
    return false;
}

bool AppWindow::handle_global_enter_key() {
    if (!obra_.abierta()) {
        return false;
    }
    if ((active_receptor_id_ == "lamef_nueva_lamina" || active_receptor_id_ == "Lamina_Nueva" ||
         active_receptor_id_ == "nuevo_panyo" || active_receptor_id_ == "Panyo_Nuevo" ||
         active_receptor_id_ == "crear_limite_por_puntos") &&
        drawing_state_.polygon_vertices.size() >= 3) {
        return close_active_polygon_receptor();
    }
    if (drawing_state_.awaiting_panyo_dir_reparto) {
        const std::uint32_t pid = drawing_state_.pending_panyo_id;
        drawing_state_.awaiting_panyo_dir_reparto = false;
        drawing_state_.pending_panyo_id = 0;
        status_bar_text_ = "Paño P" + std::to_string(pid) + ": dirección de reparto confirmada.";
        return true;
    }
    return false;
}

cad::LoadVisualScene3d AppWindow::build_active_loads_3d_scene() const {
    const auto& flt = dlg_plantillas_dxf_y_escalas_cargas_.filtro_tipos_carga();
    return cad::SceneTessellator::build_loads_3d(
        obra_,
        0,
        true,
        flt.mostrar_cargas_puntuales_nudos,
        flt.mostrar_cargas_lineales_barras,
        flt.mostrar_cargas_superficiales_panyos,
        flt.mostrar_cargas_laminas,
        flt.mostrar_cargas_termicas);
}

bool AppWindow::handle_viewport_right_click() {
    if (!obra_.abierta() || active_receptor_id_.empty()) {
        return false;
    }
    if ((active_receptor_id_ == "lamef_nueva_lamina" || active_receptor_id_ == "Lamina_Nueva" ||
         active_receptor_id_ == "nuevo_panyo" || active_receptor_id_ == "Panyo_Nuevo" ||
         active_receptor_id_ == "crear_limite_por_puntos") &&
        drawing_state_.polygon_vertices.size() >= 3) {
        return close_active_polygon_receptor();
    }
    if (drawing_state_.awaiting_panyo_dir_reparto) {
        const std::uint32_t pid = drawing_state_.pending_panyo_id;
        drawing_state_.awaiting_panyo_dir_reparto = false;
        drawing_state_.pending_panyo_id = 0;
        status_bar_text_ = "Paño P" + std::to_string(pid) + ": dirección de reparto confirmada.";
        return true;
    }
    if (drawing_state_.has_step1_point || !drawing_state_.polygon_vertices.empty()) {
        cancel_interactive_tool_step();
        status_bar_text_ = "Herramienta " + active_receptor_id_ + ": cadena / selección en curso finalizada.";
        return true;
    }
    active_receptor_id_.clear();
    sync_status_bar();
    return true;
}

bool AppWindow::apply_exact_coordinate_input(const core::Vec3d& coords_or_delta, bool is_relative) {
    if (!obra_.abierta()) {
        return false;
    }
    if (active_receptor_id_.empty()) {
        active_receptor_id_ = "Nudo_Nuevo";
    }

    core::Vec3d ref_pt{0.0, 0.0, drawing_state_.cota_trabajo_actual_m};
    if (drawing_state_.has_step1_point) {
        ref_pt = drawing_state_.step1_world_pos;
    } else if (!drawing_state_.polygon_vertices.empty()) {
        ref_pt = drawing_state_.polygon_vertices.back();
    }

    const core::Vec3d target_pt = is_relative ? (ref_pt + coords_or_delta) : coords_or_delta;
    drawing_state_.coord_input_relative = is_relative;
    drawing_state_.coord_input_x_m = coords_or_delta.x;
    drawing_state_.coord_input_y_m = coords_or_delta.y;
    drawing_state_.coord_input_z_m = coords_or_delta.z;
    return apply_world_point_to_active_receptor(target_pt, std::nullopt);
}

bool AppWindow::apply_exact_coordinate_expression(std::string_view expr) {
    if (!obra_.abierta()) {
        return false;
    }
    core::Vec3d ref_pt{0.0, 0.0, drawing_state_.cota_trabajo_actual_m};
    if (drawing_state_.has_step1_point) {
        ref_pt = drawing_state_.step1_world_pos;
    } else if (!drawing_state_.polygon_vertices.empty()) {
        ref_pt = drawing_state_.polygon_vertices.back();
    }

    const auto parsed = cad::SnapEngine::parse_coordinate_expression(
        expr, ref_pt, drawing_state_.cota_trabajo_actual_m, drawing_state_.coord_input_relative);
    if (!parsed.has_value()) {
        status_bar_text_ = "Coordenadas no válidas. Use formato 'X, Y, Z' (p.ej. '4.5, 6.0, 3.0') o relativo '@dX, dY, dZ'.";
        return false;
    }
    drawing_state_.coord_quick_expression = std::string(core::StringUtils::trim(expr));
    if (active_receptor_id_.empty()) {
        active_receptor_id_ = "Nudo_Nuevo";
    }
    return apply_world_point_to_active_receptor(*parsed, std::nullopt);
}

bool AppWindow::confirm_exact_coordinates_dialog() {
    if (active_modal_ != ActiveModalDialog::CoordenadasExactas) {
        return false;
    }
    const core::Vec3d v{
        drawing_state_.coord_input_x_m,
        drawing_state_.coord_input_y_m,
        drawing_state_.coord_input_z_m
    };
    const bool ok = apply_exact_coordinate_input(v, drawing_state_.coord_input_relative);
    if (active_modal_ == ActiveModalDialog::CoordenadasExactas) {
        active_modal_ = ActiveModalDialog::None;
    }
    return ok;
}

bool AppWindow::open_nudo_dialog_for_active_receptor(std::uint32_t nudo_id) {
    const auto* n = obra_.find_nudo(nudo_id);
    if (!n) {
        return false;
    }
    std::vector<std::uint32_t> target_ids = selected_entity_ids(cad::EntityKind::Nudo);
    if (std::find(target_ids.begin(), target_ids.end(), nudo_id) == target_ids.end()) {
        target_ids.insert(target_ids.begin(), nudo_id);
    }
    if (active_receptor_id_ == "Nudo_Describir_Vinc_Ext") {
        dlg_vinc_ext_nudo_.load_from_nudo(*n, target_ids);
        active_modal_ = ActiveModalDialog::NudoVinculacionExterior;
        status_bar_text_ = "Vinculación exterior — Nudo N" + std::to_string(nudo_id) +
                           (target_ids.size() > 1 ? (" (+" + std::to_string(target_ids.size() - 1) + " seleccionados)") : "");
        return true;
    }
    if (active_receptor_id_ == "Nudo_Describir_Vinc_Int") {
        dlg_vinc_int_nudo_.load_from_nudo(*n, target_ids);
        active_modal_ = ActiveModalDialog::NudoVinculacionInterior;
        status_bar_text_ = "Vinculación interior — Nudo N" + std::to_string(nudo_id);
        return true;
    }
    if (active_receptor_id_ == "Carga_nudo_nueva_carga" ||
        active_receptor_id_ == "Carga_nudo_editar_carga" ||
        active_receptor_id_ == "Carga_nudo_desp_y_giros_prescritos" ||
        active_receptor_id_ == "Editar_hipotesis_carga_nudo") {
        auto modo = ModoDialogoCarga::NuevaCarga;
        if (active_receptor_id_ == "Carga_nudo_editar_carga") {
            modo = ModoDialogoCarga::EditarCarga;
        } else if (active_receptor_id_ == "Carga_nudo_desp_y_giros_prescritos") {
            modo = ModoDialogoCarga::DesplazamientosPrescritos;
        } else if (active_receptor_id_ == "Editar_hipotesis_carga_nudo") {
            modo = ModoDialogoCarga::CambiarHipotesis;
        }
        dlg_carga_nudo_.load_for_nudo(obra_, nudo_id, modo, target_ids);
        active_modal_ = ActiveModalDialog::CargaNudo;
        status_bar_text_ = "Cargas y desplazamientos prescritos — Nudo N" + std::to_string(nudo_id);
        return true;
    }
    return false;
}

bool AppWindow::open_barra_dialog_for_active_receptor(std::uint32_t barra_id) {
    const auto* b = obra_.find_barra(barra_id);
    if (!b) {
        return false;
    }
    std::vector<std::uint32_t> target_ids = selected_entity_ids(cad::EntityKind::Barra);
    if (std::find(target_ids.begin(), target_ids.end(), barra_id) == target_ids.end()) {
        target_ids.insert(target_ids.begin(), barra_id);
    }
    if (active_receptor_id_ == "Calculo_comprueba_elementos" || active_receptor_id_ == "Calculo_comprobaciones_ELU") {
        return open_comprobacion_barra_detallada_dialog(barra_id);
    }
    if (active_receptor_id_ == "Barra_Describir" || active_receptor_id_ == "Barra_DescribirMaterial") {
        dlg_describir_barra_.load_from_barra(obra_, *b, target_ids);
        active_modal_ = ActiveModalDialog::BarraDescribirPerfil;
        status_bar_text_ = "Describir perfil y material — Barra B" + std::to_string(barra_id) +
                           " (" + b->perfil + " / " + b->material + ")";
        return true;
    }
    if (active_receptor_id_ == "Barra_DescribirEnrase") {
        dlg_disposicion_barra_.load_from_barra(*b, target_ids);
        active_modal_ = ActiveModalDialog::BarraDisposicion;
        status_bar_text_ = "Describir disposición (ángulo de giro, ajuste y desplazamientos) — Barra B" +
                           std::to_string(barra_id);
        return true;
    }
    if (active_receptor_id_ == "Barra_Pandeo") {
        dlg_pandeo_barra_.load_from_barra(*b, target_ids);
        active_modal_ = ActiveModalDialog::BarraPandeo;
        status_bar_text_ = "Coeficientes de pandeo (beta_xy, beta_xz / Lk) — Barra B" +
                           std::to_string(barra_id);
        return true;
    }
    if (active_receptor_id_ == "Barra_Pandeo_Lateral") {
        dlg_pandeo_lateral_barra_.load_from_barra(*b, target_ids);
        active_modal_ = ActiveModalDialog::BarraPandeoLateral;
        status_bar_text_ = "Pandeo lateral (alas superior/inferior y coeficiente C1) — Barra B" +
                           std::to_string(barra_id);
        return true;
    }
    if (active_receptor_id_ == "Barra_Flecha_Limite") {
        dlg_flecha_barra_.load_from_barra(*b, target_ids);
        active_modal_ = ActiveModalDialog::BarraFlechaLimite;
        status_bar_text_ = "Flecha límite (L/N, absoluta, secante/tangente) — Barra B" +
                           std::to_string(barra_id);
        return true;
    }
    if (active_receptor_id_ == "Barra_Articular" ||
        active_receptor_id_ == "Barra_Empotramiento_Extremos_Pieza") {
        dlg_empotramiento_barra_.load_from_barra(*b, target_ids);
        if (active_receptor_id_ == "Barra_Articular") {
            // Al abrir con Barra_Articular, preparar biarticulado o alternar articulación
            dlg_empotramiento_barra_.articular_extremo_inicial();
            dlg_empotramiento_barra_.articular_extremo_final();
        }
        active_modal_ = ActiveModalDialog::BarraEmpotramiento;
        status_bar_text_ = "Empotramiento y articulaciones en extremos — Barra B" +
                           std::to_string(barra_id);
        return true;
    }
    if (active_receptor_id_ == "Carga_barra_nueva_carga" ||
        active_receptor_id_ == "Carga_barra_editar_carga" ||
        active_receptor_id_ == "Editar_hipotesis_cargas_barras") {
        auto modo = ModoDialogoCarga::NuevaCarga;
        if (active_receptor_id_ == "Carga_barra_editar_carga") {
            modo = ModoDialogoCarga::EditarCarga;
        } else if (active_receptor_id_ == "Editar_hipotesis_cargas_barras") {
            modo = ModoDialogoCarga::CambiarHipotesis;
        }
        dlg_carga_barra_.load_for_barra(obra_, barra_id, modo, target_ids);
        active_modal_ = ActiveModalDialog::CargaBarra;
        status_bar_text_ = "Cargas sobre barras — Barra B" + std::to_string(barra_id);
        return true;
    }
    return false;
}

bool AppWindow::open_panyo_dialog_for_active_receptor(std::uint32_t panyo_id) {
    if (!obra_.find_panyo(panyo_id)) {
        return false;
    }
    std::vector<std::uint32_t> target_ids = selected_entity_ids(cad::EntityKind::Panyo);
    if (std::find(target_ids.begin(), target_ids.end(), panyo_id) == target_ids.end()) {
        target_ids.insert(target_ids.begin(), panyo_id);
    }
    if (active_receptor_id_ == "editar_panyo" ||
        active_receptor_id_ == "nueva_superficie_carga" ||
        active_receptor_id_ == "editar_superficie_carga" ||
        active_receptor_id_ == "Editar_hipotesis_superficie_carga") {
        auto modo = ModoDialogoCarga::NuevaCarga;
        if (active_receptor_id_ == "editar_superficie_carga" || active_receptor_id_ == "editar_panyo") {
            modo = ModoDialogoCarga::EditarCarga;
        } else if (active_receptor_id_ == "Editar_hipotesis_superficie_carga") {
            modo = ModoDialogoCarga::CambiarHipotesis;
        }
        dlg_carga_panyo_.load_for_panyo(
            obra_, panyo_id, modo, target_ids, active_receptor_id_ == "editar_panyo");
        active_modal_ = ActiveModalDialog::CargaSuperficialPanyo;
        status_bar_text_ = (active_receptor_id_ == "editar_panyo")
                               ? ("Edición de propiedades y reparto del paño — Paño P" + std::to_string(panyo_id))
                               : ("Carga superficial sobre paño — Paño P" + std::to_string(panyo_id));
        return true;
    }
    return false;
}

bool AppWindow::open_lamina_dialog_for_active_receptor(std::uint32_t lamina_id) {
    if (!obra_.find_lamina(lamina_id)) {
        return false;
    }
    std::vector<std::uint32_t> target_ids = selected_entity_ids(cad::EntityKind::Lamina);
    if (std::find(target_ids.begin(), target_ids.end(), lamina_id) == target_ids.end()) {
        target_ids.insert(target_ids.begin(), lamina_id);
    }
    if (active_receptor_id_ == "lamef_desc_seccion" || active_receptor_id_ == "lamef_material" ||
        active_receptor_id_ == "lamef_enrase" || active_receptor_id_ == "lamef_vinc_int_aristas" ||
        active_receptor_id_ == "lamef_vinc_ext_aristas" || active_receptor_id_ == "lamef_bandas_integracion" ||
        active_receptor_id_ == "lamef_edfrig" || active_receptor_id_ == "lamef_discretizacion" ||
        active_receptor_id_ == "lamef_ed_angulo_giro_ejes_lamina" ||
        active_receptor_id_ == "lamef_set_arista_define_eje_x") {
        dlg_propiedades_lamina_mef_.load_from_lamina(obra_, lamina_id, target_ids);
        active_modal_ = ActiveModalDialog::PropiedadesLaminaMef;
        status_bar_text_ = "Propiedades de Lámina MEF — Lámina L" + std::to_string(lamina_id);
        return true;
    }
    if (active_receptor_id_ == "nueva_carga_lamina" ||
        active_receptor_id_ == "editar_carga_lamina" ||
        active_receptor_id_ == "editar_hipotesis_cargas_laminas") {
        auto modo = ModoDialogoCarga::NuevaCarga;
        if (active_receptor_id_ == "editar_carga_lamina") {
            modo = ModoDialogoCarga::EditarCarga;
        } else if (active_receptor_id_ == "editar_hipotesis_cargas_laminas") {
            modo = ModoDialogoCarga::CambiarHipotesis;
        }
        dlg_carga_lamina_.load_for_lamina(obra_, lamina_id, modo, target_ids);
        active_modal_ = ActiveModalDialog::CargaLamina;
        status_bar_text_ = "Cargas sobre láminas MEF — Lámina L" + std::to_string(lamina_id);
        return true;
    }
    return false;
}

bool AppWindow::confirm_nudo_vinc_ext_dialog() {
    if (active_modal_ != ActiveModalDialog::NudoVinculacionExterior) {
        return false;
    }
    const bool ok = dlg_vinc_ext_nudo_.apply_to_obra(obra_);
    active_modal_ = ActiveModalDialog::None;
    if (ok) {
        const auto& ids = dlg_vinc_ext_nudo_.target_nudo_ids();
        status_bar_text_ = "Vinculación exterior (" +
                           std::string(DialogoVinculacionExteriorNudo::nombre_tipo(dlg_vinc_ext_nudo_.tipo())) +
                           ") aplicada a " + std::to_string(ids.size()) + " nudo(s).";
    }
    return ok;
}

bool AppWindow::confirm_nudo_vinc_int_dialog() {
    if (active_modal_ != ActiveModalDialog::NudoVinculacionInterior) {
        return false;
    }
    const bool ok = dlg_vinc_int_nudo_.apply_to_obra(obra_);
    active_modal_ = ActiveModalDialog::None;
    if (ok) {
        status_bar_text_ = "Vinculación interior (alpha = " +
                           std::to_string(core::round_decimals(dlg_vinc_int_nudo_.grado_empotramiento(), 2)) +
                           ") aplicada.";
    }
    return ok;
}

bool AppWindow::confirm_barra_describir_dialog() {
    if (active_modal_ != ActiveModalDialog::BarraDescribirPerfil) {
        return false;
    }
    const bool ok = dlg_describir_barra_.apply_to_obra(
        obra_,
        drawing_state_.active_bar_profile,
        drawing_state_.active_bar_material);
    active_modal_ = ActiveModalDialog::None;
    if (ok) {
        status_bar_text_ = "Perfil y material actualizados: " +
                           dlg_describir_barra_.perfil() + " (" +
                           dlg_describir_barra_.material() + ").";
    }
    return ok;
}

bool AppWindow::confirm_barra_disposicion_dialog() {
    if (active_modal_ != ActiveModalDialog::BarraDisposicion) {
        return false;
    }
    const bool ok = dlg_disposicion_barra_.apply_to_obra(obra_);
    active_modal_ = ActiveModalDialog::None;
    if (ok) {
        status_bar_text_ = "Disposición de barra actualizada (giro = " +
                           std::to_string(core::round_decimals(dlg_disposicion_barra_.angulo_giro_deg(), 1)) +
                           " deg, ajuste = " +
                           std::string(DialogoDisposicionBarra::nombre_punto_ajuste(dlg_disposicion_barra_.punto_ajuste())) + ").";
    }
    return ok;
}

bool AppWindow::confirm_barra_pandeo_dialog() {
    if (active_modal_ != ActiveModalDialog::BarraPandeo) {
        return false;
    }
    const bool ok = dlg_pandeo_barra_.apply_to_obra(obra_);
    active_modal_ = ActiveModalDialog::None;
    if (ok) {
        status_bar_text_ = "Coeficientes de pandeo actualizados (beta_xy = " +
                           std::to_string(core::round_decimals(dlg_pandeo_barra_.datos().beta_xy, 2)) +
                           ", beta_xz = " +
                           std::to_string(core::round_decimals(dlg_pandeo_barra_.datos().beta_xz, 2)) + ").";
    }
    return ok;
}

bool AppWindow::confirm_barra_pandeo_lateral_dialog() {
    if (active_modal_ != ActiveModalDialog::BarraPandeoLateral) {
        return false;
    }
    const bool ok = dlg_pandeo_lateral_barra_.apply_to_obra(obra_);
    active_modal_ = ActiveModalDialog::None;
    if (ok) {
        status_bar_text_ = "Pandeo lateral actualizado (beta_LT sup = " +
                           std::to_string(core::round_decimals(dlg_pandeo_lateral_barra_.datos().beta_lt_ala_sup, 2)) +
                           ", C1 = " +
                           std::to_string(core::round_decimals(dlg_pandeo_lateral_barra_.datos().coeficiente_c1, 2)) + ").";
    }
    return ok;
}

bool AppWindow::confirm_barra_flecha_dialog() {
    if (active_modal_ != ActiveModalDialog::BarraFlechaLimite) {
        return false;
    }
    const bool ok = dlg_flecha_barra_.apply_to_obra(obra_);
    active_modal_ = ActiveModalDialog::None;
    if (ok) {
        status_bar_text_ = "Límites de flecha actualizados (L/" +
                           std::to_string(static_cast<int>(std::round(dlg_flecha_barra_.datos().flecha_total_plazo_infinito.divisor_relativo_l_n))) + ").";
    }
    return ok;
}

bool AppWindow::confirm_barra_empotramiento_dialog() {
    if (active_modal_ != ActiveModalDialog::BarraEmpotramiento) {
        return false;
    }
    const bool ok = dlg_empotramiento_barra_.apply_to_obra(obra_);
    active_modal_ = ActiveModalDialog::None;
    if (ok) {
        status_bar_text_ = "Empotramiento y rigideces rotacionales en extremos actualizados.";
    }
    return ok;
}

bool AppWindow::confirm_active_node_or_bar_modal_dialog() {
    switch (active_modal_) {
        case ActiveModalDialog::NudoVinculacionExterior: return confirm_nudo_vinc_ext_dialog();
        case ActiveModalDialog::NudoVinculacionInterior: return confirm_nudo_vinc_int_dialog();
        case ActiveModalDialog::BarraDescribirPerfil:    return confirm_barra_describir_dialog();
        case ActiveModalDialog::BarraDisposicion:        return confirm_barra_disposicion_dialog();
        case ActiveModalDialog::BarraPandeo:             return confirm_barra_pandeo_dialog();
        case ActiveModalDialog::BarraPandeoLateral:      return confirm_barra_pandeo_lateral_dialog();
        case ActiveModalDialog::BarraFlechaLimite:       return confirm_barra_flecha_dialog();
        case ActiveModalDialog::BarraEmpotramiento:      return confirm_barra_empotramiento_dialog();
        case ActiveModalDialog::CargaNudo:               return confirm_carga_nudo_dialog();
        case ActiveModalDialog::CargaBarra:              return confirm_carga_barra_dialog();
        case ActiveModalDialog::CargaSuperficialPanyo:   return confirm_carga_superficial_panyo_dialog();
        case ActiveModalDialog::CargaLamina:             return confirm_carga_lamina_dialog();
        default: return false;
    }
}

bool AppWindow::confirm_carga_nudo_dialog() {
    if (active_modal_ != ActiveModalDialog::CargaNudo) {
        return false;
    }
    const bool ok = dlg_carga_nudo_.apply_to_obra(obra_);
    active_modal_ = ActiveModalDialog::None;
    if (ok) {
        status_bar_text_ = "Carga en nudo aplicada (" +
                           dlg_carga_nudo_.current_hipotesis_label(obra_) + ").";
    }
    return ok;
}

bool AppWindow::confirm_carga_barra_dialog() {
    if (active_modal_ != ActiveModalDialog::CargaBarra) {
        return false;
    }
    const bool ok = dlg_carga_barra_.apply_to_obra(obra_);
    active_modal_ = ActiveModalDialog::None;
    if (ok) {
        status_bar_text_ = "Carga en barra (" +
                           std::string(DialogoCargaBarra::nombre_tipo(dlg_carga_barra_.tipo())) +
                           ", " + dlg_carga_barra_.current_hipotesis_label(obra_) + ") aplicada.";
    }
    return ok;
}

bool AppWindow::confirm_carga_superficial_panyo_dialog() {
    if (active_modal_ != ActiveModalDialog::CargaSuperficialPanyo) {
        return false;
    }
    const bool ok = dlg_carga_panyo_.apply_to_obra(obra_);
    active_modal_ = ActiveModalDialog::None;
    if (ok) {
        status_bar_text_ = "Carga superficial en paño aplicada (q = " +
                           std::to_string(core::round_decimals(dlg_carga_panyo_.valor_kn_m2(), 2)) +
                           " kN/m², reparto a barras actualizado).";
    }
    return ok;
}

bool AppWindow::confirm_carga_lamina_dialog() {
    if (active_modal_ != ActiveModalDialog::CargaLamina) {
        return false;
    }
    const bool ok = dlg_carga_lamina_.apply_to_obra(obra_);
    active_modal_ = ActiveModalDialog::None;
    if (ok) {
        status_bar_text_ = "Carga en lámina (" +
                           std::string(DialogoCargaLamina::nombre_tipo(dlg_carga_lamina_.tipo())) +
                           ") aplicada.";
    }
    return ok;
}

bool AppWindow::confirm_active_load_modal_dialog() {
    switch (active_modal_) {
        case ActiveModalDialog::CargaNudo:             return confirm_carga_nudo_dialog();
        case ActiveModalDialog::CargaBarra:            return confirm_carga_barra_dialog();
        case ActiveModalDialog::CargaSuperficialPanyo: return confirm_carga_superficial_panyo_dialog();
        case ActiveModalDialog::CargaLamina:           return confirm_carga_lamina_dialog();
        default: return false;
    }
}

bool AppWindow::open_generador_porticos_dialog() {
    dlg_generador_porticos_.load_from_config(wizard_nueva_obra_.config_generador_porticos());
    active_modal_ = ActiveModalDialog::GeneradorPorticos;
    status_bar_text_ = "Generador de Pórticos (ed3genport): configure pórticos, vanos, correas, nieve y viento.";
    return true;
}

bool AppWindow::confirm_generador_porticos_dialog() {
    if (active_modal_ != ActiveModalDialog::GeneradorPorticos) {
        return false;
    }
    clear_calculated_results();
    const auto res = dlg_generador_porticos_.apply_to_obra(obra_);
    wizard_nueva_obra_.config_generador_porticos_mut() = dlg_generador_porticos_.config();
    wizard_nueva_obra_.rebuild_preview_wireframe();

    dlg_datos_generales_.set_modo_asistente_inicial(true);
    dlg_datos_generales_.set_submodal_activo(SubmodalDatosGenerales::Ninguno);
    dlg_datos_generales_.load_from_obra(obra_);
    active_modal_ = ActiveModalDialog::DatosGenerales;
    status_bar_text_ = "Generador de Pórticos exportado a la obra: " +
                       std::to_string(res.nudos_creados) + " nudos, " +
                       std::to_string(res.barras_creadas) + " barras, " +
                       std::to_string(res.panyos_creados) + " paños, " +
                       std::to_string(res.hipotesis_creadas) + " hipótesis (Correa óptima: " +
                       res.dimensionamiento_correas.perfil_optimo + ").";
    return true;
}

bool AppWindow::open_importacion_dxf_ifc_dialog(ModoCreacionNuevaObra modo) {
    if (modo != ModoCreacionNuevaObra::ImportacionDxfDwgTxt &&
        modo != ModoCreacionNuevaObra::IntroduccionAutomaticaIFC) {
        modo = ModoCreacionNuevaObra::ImportacionDxfDwgTxt;
    }
    wizard_nueva_obra_.set_modo_seleccionado(modo);
    active_modal_ = ActiveModalDialog::ImportacionDxfIfc;
    status_bar_text_ = (modo == ModoCreacionNuevaObra::IntroduccionAutomaticaIFC)
        ? "Asistente de introducción automática BIM IFC: seleccione el fichero .ifc a importar."
        : "Asistente de importación DXF / DWG / TXT: seleccione el fichero .dxf o .txt a importar.";
    return true;
}

bool AppWindow::confirm_importacion_dxf_ifc_dialog() {
    if (active_modal_ != ActiveModalDialog::ImportacionDxfIfc) {
        return false;
    }
    clear_calculated_results();
    if (!wizard_nueva_obra_.apply_creation_mode(obra_)) {
        return false;
    }
    dlg_datos_generales_.set_modo_asistente_inicial(true);
    dlg_datos_generales_.set_submodal_activo(SubmodalDatosGenerales::Ninguno);
    dlg_datos_generales_.load_from_obra(obra_);
    active_modal_ = ActiveModalDialog::DatosGenerales;
    status_bar_text_ = wizard_nueva_obra_.ultimo_resultado_importacion().resumen;
    return true;
}

// -----------------------------------------------------------------------------
// Fase 14 (A-039 / P-15.5 / T-024): Apertura y confirmación de Consulta 3D,
// Edición Modal de Zapatas/Placas de Anclaje y Exportación a Disco
// -----------------------------------------------------------------------------

bool AppWindow::open_consulta_resultados_3d_dialog() {
    if (last_solver_summary_.resultados_hipotesis.empty() &&
        (!obra_.estructura().barras.empty() || !obra_.estructura().laminas.empty())) {
        last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
    }
    if (last_design_summary_.comprobaciones_barras.empty() && !obra_.estructura().barras.empty()) {
        last_design_summary_ = codes::MemberDesignEngine::comprobar_todas_las_barras(obra_, last_solver_summary_);
    }
    dlg_consulta_resultados_3d_.sync_with_results(obra_, last_solver_summary_);
    dlg_consulta_resultados_3d_.apply_to_visualization(
        obra_, last_solver_summary_, last_design_summary_,
        last_deformed_scene_, last_bar_diagrams_, last_shell_isovalues_,
        last_support_reactions_, last_utilization_colors_);
    active_modal_ = ActiveModalDialog::ConsultaResultados3d;
    status_bar_text_ = "Consulta de Resultados 3D activa: " +
                       dlg_consulta_resultados_3d_.current_case_label(obra_, last_solver_summary_);
    return true;
}

bool AppWindow::confirm_consulta_resultados_3d_dialog() {
    if (active_modal_ != ActiveModalDialog::ConsultaResultados3d) {
        return false;
    }
    if (last_solver_summary_.resultados_hipotesis.empty() &&
        (!obra_.estructura().barras.empty() || !obra_.estructura().laminas.empty())) {
        last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
    }
    if (last_design_summary_.comprobaciones_barras.empty() && !obra_.estructura().barras.empty()) {
        last_design_summary_ = codes::MemberDesignEngine::comprobar_todas_las_barras(obra_, last_solver_summary_);
    }
    dlg_consulta_resultados_3d_.apply_to_visualization(
        obra_, last_solver_summary_, last_design_summary_,
        last_deformed_scene_, last_bar_diagrams_, last_shell_isovalues_,
        last_support_reactions_, last_utilization_colors_);
    active_modal_ = ActiveModalDialog::None;
    status_bar_text_ = "Visualización 3D actualizada (" +
                       dlg_consulta_resultados_3d_.current_case_label(obra_, last_solver_summary_) +
                       ", u_max = " + std::to_string(last_deformed_scene_.desplazamiento_maximo_mm) + " mm).";
    return true;
}

bool AppWindow::open_edicion_cimentacion_dialog(
    ModoElementoCimentacionModal modo, std::uint32_t element_id) {
    if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
        last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
    }
    if (last_foundation_model_.zapatas.empty() && last_foundation_model_.encepados.empty()) {
        last_foundation_model_ = foundation::FoundationEngine::generate_automatic_foundation(
            obra_, &last_solver_summary_, false, true);
    }
    if (modo == ModoElementoCimentacionModal::Zapata) {
        dlg_edicion_cimentacion_.load_zapata(obra_, last_foundation_model_, element_id);
    } else if (modo == ModoElementoCimentacionModal::Encepado) {
        dlg_edicion_cimentacion_.load_encepado(obra_, last_foundation_model_, element_id);
    } else {
        dlg_edicion_cimentacion_.load_viga(obra_, last_foundation_model_, element_id);
    }
    active_modal_ = ActiveModalDialog::EdicionElementoCimentacion;
    status_bar_text_ = "Edición de Cimentación: " + dlg_edicion_cimentacion_.diagnostico_en_vivo();
    return true;
}

bool AppWindow::confirm_edicion_cimentacion_dialog() {
    if (active_modal_ != ActiveModalDialog::EdicionElementoCimentacion) {
        return false;
    }
    if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
        last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
    }
    dlg_edicion_cimentacion_.comprobar_en_vivo(obra_, last_solver_summary_);
    dlg_edicion_cimentacion_.apply_to_foundation(obra_, last_foundation_model_);
    active_modal_ = ActiveModalDialog::None;
    status_bar_text_ = "Cimentación actualizada: " + dlg_edicion_cimentacion_.diagnostico_en_vivo();
    return true;
}

bool AppWindow::open_edicion_placa_anclaje_dialog(std::uint32_t nudo_o_placa_id) {
    if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
        last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
    }
    if (last_baseplates_.empty()) {
        last_baseplates_ = connections::ConnectionsEngine::generar_todas_las_placas_anclaje(obra_);
    }
    dlg_edicion_placa_anclaje_.load_from_baseplate(obra_, last_baseplates_, nudo_o_placa_id);
    dlg_edicion_placa_anclaje_.comprobar_en_vivo(obra_, last_solver_summary_);
    active_modal_ = ActiveModalDialog::EdicionPlacaAnclaje;
    status_bar_text_ = "Edición de Placa de Anclaje: " + dlg_edicion_placa_anclaje_.diagnostico_en_vivo();
    return true;
}

bool AppWindow::confirm_edicion_placa_anclaje_dialog() {
    if (active_modal_ != ActiveModalDialog::EdicionPlacaAnclaje) {
        return false;
    }
    if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
        last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
    }
    dlg_edicion_placa_anclaje_.comprobar_en_vivo(obra_, last_solver_summary_);
    dlg_edicion_placa_anclaje_.apply_to_baseplates(last_baseplates_);
    active_modal_ = ActiveModalDialog::None;
    status_bar_text_ = "Placa de anclaje guardada: " + dlg_edicion_placa_anclaje_.diagnostico_en_vivo();
    return true;
}

bool AppWindow::open_exportacion_fichero_dialog(CategoriaExportacionFichero cat) {
    const std::string base_name = obra_.datos_generales().clave.empty()
                                      ? "ObraCypeClon"
                                      : obra_.datos_generales().clave;
    dlg_exportacion_fichero_.configure_for_category(cat, base_name);
    active_modal_ = ActiveModalDialog::ExportacionFichero;
    status_bar_text_ = "Exportar a disco (" +
                       std::string(DialogoExportacionFichero::nombre_categoria(cat)) +
                       "): " + dlg_exportacion_fichero_.ruta_fichero_salida();
    return true;
}

bool AppWindow::confirm_exportacion_fichero_dialog() {
    if (active_modal_ != ActiveModalDialog::ExportacionFichero) {
        return false;
    }
    if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
        last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
    }
    std::size_t bytes_written = 0;
    const bool ok = dlg_exportacion_fichero_.export_to_disk(
        obra_, last_solver_summary_, last_design_summary_,
        last_connections_, last_baseplates_, last_foundation_model_,
        last_report_doc_, last_exported_payload_, bytes_written);
    status_bar_text_ = dlg_exportacion_fichero_.ultimo_mensaje_estado();
    if (ok) {
        active_modal_ = ActiveModalDialog::None;
    }
    return ok;
}

// -----------------------------------------------------------------------------
// Fase 15 (A-040 / P-16.1 / T-025): Apertura y confirmación de Editores Modales
// de Pilares H.A., Vigas/Pórticos H.A. y Uniones Metálicas
// -----------------------------------------------------------------------------

bool AppWindow::open_editor_pilar_hormigon_dialog(std::uint32_t pilar_o_barra_id, std::size_t tramo_idx) {
    if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
        last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
    }
    dlg_editor_pilar_hormigon_.load_from_obra(obra_, last_solver_summary_, pilar_o_barra_id, tramo_idx);
    active_modal_ = ActiveModalDialog::EditorPilarHormigon;
    status_bar_text_ = "Editor Avanzado de Pilares H.A.: " + dlg_editor_pilar_hormigon_.diagnostico_en_vivo();
    return true;
}

bool AppWindow::confirm_editor_pilar_hormigon_dialog() {
    if (active_modal_ != ActiveModalDialog::EditorPilarHormigon) {
        return false;
    }
    if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
        last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
    }
    const bool ok = dlg_editor_pilar_hormigon_.apply_to_obra(obra_, last_solver_summary_);
    active_modal_ = ActiveModalDialog::None;
    status_bar_text_ = "Armado de pilar H.A. actualizado: " + dlg_editor_pilar_hormigon_.diagnostico_en_vivo();
    return ok;
}

bool AppWindow::open_editor_viga_hormigon_dialog(std::uint32_t portico_o_barra_id, std::size_t vano_idx) {
    if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
        last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
    }
    dlg_editor_viga_hormigon_.load_from_obra(obra_, last_solver_summary_, portico_o_barra_id, vano_idx);
    active_modal_ = ActiveModalDialog::EditorVigaPorticoHormigon;
    status_bar_text_ = "Editor Avanzado de Pórticos/Vigas H.A.: " + dlg_editor_viga_hormigon_.diagnostico_en_vivo();
    return true;
}

bool AppWindow::confirm_editor_viga_hormigon_dialog() {
    if (active_modal_ != ActiveModalDialog::EditorVigaPorticoHormigon) {
        return false;
    }
    if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
        last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
    }
    const bool ok = dlg_editor_viga_hormigon_.apply_to_obra(obra_, last_solver_summary_);
    active_modal_ = ActiveModalDialog::None;
    status_bar_text_ = "Armado de pórtico/viga H.A. actualizado: " + dlg_editor_viga_hormigon_.diagnostico_en_vivo();
    return ok;
}

bool AppWindow::open_editor_union_metalica_dialog(std::uint32_t nudo_o_union_id) {
    if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
        last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
    }
    dlg_editor_union_metalica_.load_from_connections(obra_, last_solver_summary_, last_connections_, nudo_o_union_id);
    active_modal_ = ActiveModalDialog::EditorUnionMetalica;
    status_bar_text_ = "Editor de Uniones Soldadas y Atornilladas: " + dlg_editor_union_metalica_.diagnostico_en_vivo();
    return true;
}

bool AppWindow::confirm_editor_union_metalica_dialog() {
    if (active_modal_ != ActiveModalDialog::EditorUnionMetalica) {
        return false;
    }
    if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
        last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
    }
    dlg_editor_union_metalica_.comprobar_en_vivo(obra_, last_solver_summary_);
    const bool ok = dlg_editor_union_metalica_.apply_to_connections(obra_, last_connections_, true);
    active_modal_ = ActiveModalDialog::None;
    status_bar_text_ = "Unión metálica guardada y rigidez Sj aplicada: " + dlg_editor_union_metalica_.diagnostico_en_vivo();
    return ok;
}

// -----------------------------------------------------------------------------
// Fase 15 (A-041 / P-16.2 / T-026): Gestión Interactiva de Proyectos `.ed3`,
// Menú Contextual en Lienzo 3D y Cursor Puntual de Lectura sobre Barras
// -----------------------------------------------------------------------------

bool AppWindow::open_gestion_archivos_ed3_dialog() {
    dlg_gestion_archivos_ed3_.sync_from_obra_and_welcome(obra_, welcome_);
    if (!active_ed3_path_.empty()) {
        dlg_gestion_archivos_ed3_.set_ruta_fichero_ed3(active_ed3_path_.string());
    }
    active_modal_ = ActiveModalDialog::GestionArchivosEd3;
    status_bar_text_ = "Gestión de archivos de proyecto (.ed3): " + dlg_gestion_archivos_ed3_.ruta_fichero_ed3();
    return true;
}

bool AppWindow::confirm_gestion_archivos_ed3_open() {
    if (active_modal_ != ActiveModalDialog::GestionArchivosEd3) {
        return false;
    }
    clear_calculated_results();
    const bool ok = dlg_gestion_archivos_ed3_.load_project_from_disk(obra_, welcome_);
    status_bar_text_ = dlg_gestion_archivos_ed3_.ultimo_mensaje_estado();
    if (ok) {
        active_ed3_path_ = dlg_gestion_archivos_ed3_.ruta_fichero_ed3();
        active_modal_ = ActiveModalDialog::None;
    }
    return ok;
}

bool AppWindow::confirm_gestion_archivos_ed3_save() {
    if (active_modal_ != ActiveModalDialog::GestionArchivosEd3) {
        return false;
    }
    const bool ok = dlg_gestion_archivos_ed3_.save_project_to_disk(obra_, welcome_);
    status_bar_text_ = dlg_gestion_archivos_ed3_.ultimo_mensaje_estado();
    if (ok) {
        active_ed3_path_ = dlg_gestion_archivos_ed3_.ruta_fichero_ed3();
        active_modal_ = ActiveModalDialog::None;
    }
    return ok;
}

bool AppWindow::save_active_obra_ed3(const std::filesystem::path& target_path) {
    std::filesystem::path p = target_path;
    if (p.empty()) {
        if (!active_ed3_path_.empty()) {
            p = active_ed3_path_;
        } else {
            const std::string clave = obra_.datos_generales().clave.empty() ? "Obra1" : obra_.datos_generales().clave;
            p = std::filesystem::path(clave + ".ed3");
        }
    }
    return save_active_obra_ed3_as(p);
}

bool AppWindow::save_active_obra_ed3_as(const std::filesystem::path& target_path) {
    if (target_path.empty()) {
        return false;
    }
    dlg_gestion_archivos_ed3_.set_ruta_fichero_ed3(target_path.string());
    dlg_gestion_archivos_ed3_.set_descripcion_obra(obra_.datos_generales().descripcion);
    const bool ok = dlg_gestion_archivos_ed3_.save_project_to_disk(obra_, welcome_);
    status_bar_text_ = dlg_gestion_archivos_ed3_.ultimo_mensaje_estado();
    if (ok) {
        active_ed3_path_ = dlg_gestion_archivos_ed3_.ruta_fichero_ed3();
    }
    return ok;
}

bool AppWindow::load_obra_ed3_from_path(const std::filesystem::path& source_path) {
    if (source_path.empty()) {
        return false;
    }
    clear_calculated_results();
    dlg_gestion_archivos_ed3_.set_ruta_fichero_ed3(source_path.string());
    const bool ok = dlg_gestion_archivos_ed3_.load_project_from_disk(obra_, welcome_);
    status_bar_text_ = dlg_gestion_archivos_ed3_.ultimo_mensaje_estado();
    if (ok) {
        active_ed3_path_ = dlg_gestion_archivos_ed3_.ruta_fichero_ed3();
    }
    return ok;
}

bool AppWindow::open_viewport_context_menu(int screen_x, int screen_y, int viewport_w, int viewport_h) {
    if (!obra_.abierta()) {
        return false;
    }
    context_menu_3d_ = {};
    context_menu_3d_.visible = true;
    context_menu_3d_.screen_x = screen_x;
    context_menu_3d_.screen_y = screen_y;

    if (const auto* av = mdi_manager_.active_view()) {
        const auto cat_filter = build_category_filter();
        picker_.rebuild_index(obra_, cat_filter);
        context_menu_3d_.target_entity = picker_.pick_entity(
            obra_, screen_x, screen_y, av->camera, viewport_w, viewport_h, 18.0, cat_filter);
    }

    if (context_menu_3d_.target_entity.has_value()) {
        const auto& hit = *context_menu_3d_.target_entity;
        if (hit.kind == cad::EntityKind::Barra) {
            const std::string bid_s = std::to_string(hit.entity_id);
            context_menu_3d_.items = {
                {"Barra_Describir", "Describir perfil y material (Barra B" + bid_s + ")", true},
                {"Barra_DescribirEnrase", "Describir disposición y ajuste (B" + bid_s + ")", true},
                {"Barra_Pandeo", "Coeficientes de pandeo β (B" + bid_s + ")", true},
                {"Barra_Flecha_Limite", "Flecha límite L/N (B" + bid_s + ")", true},
                {"Carga_barra_nueva_carga", "Introducir carga sobre barra (B" + bid_s + ")", true},
                {"mar3dbarra_esfuerzos_en_posicion", "Consultar esfuerzos en abscisa x (B" + bid_s + ")", true},
                {"pilares_armaduras", "Editor Avanzado de Pilar H.A. (B" + bid_s + ")", true},
                {"pv_ed_editar_todos_portico", "Editor Avanzado de Viga/Pórtico H.A. (B" + bid_s + ")", true},
                {"Barra_Borrar", "Borrar barra B" + bid_s, true}
            };
        } else if (hit.kind == cad::EntityKind::Nudo) {
            const std::string nid_s = std::to_string(hit.entity_id);
            context_menu_3d_.items = {
                {"Nudo_Describir_Vinc_Ext", "Vinculación exterior (Nudo N" + nid_s + ")", true},
                {"Nudo_Describir_Vinc_Int", "Vinculación interior (Nudo N" + nid_s + ")", true},
                {"Carga_nudo_nueva_carga", "Introducir carga puntual en nudo (N" + nid_s + ")", true},
                {"ued_editar", "Editar unión metálica en nudo (N" + nid_s + ")", true},
                {"Placas_Anclaje_editar", "Editar placa de anclaje en nudo (N" + nid_s + ")", true},
                {"editar_zapata", "Editar zapata / encepado en nudo (N" + nid_s + ")", true},
                {"Nudo_Borrar", "Borrar nudo N" + nid_s, true}
            };
        } else if (hit.kind == cad::EntityKind::Lamina) {
            const std::string lid_s = std::to_string(hit.entity_id);
            context_menu_3d_.items = {
                {"nueva_carga_lamina", "Introducir carga sobre lámina L" + lid_s, true},
                {"Calculo_esfuerzos3D", "Consultar isovalores MEF en láminas", true},
                {"Lamina_Borrar", "Borrar lámina L" + lid_s, true}
            };
        } else if (hit.kind == cad::EntityKind::Panyo) {
            const std::string pid_s = std::to_string(hit.entity_id);
            context_menu_3d_.items = {
                {"editar_panyo", "Editar propiedades y reparto del paño P" + pid_s, true},
                {"seleccionar_direcc_panyo", "Cambiar dirección de reparto (P" + pid_s + ")", true},
                {"nueva_superficie_carga", "Introducir carga superficial en paño P" + pid_s, true},
                {"editar_superficie_carga", "Editar cargas superficiales (P" + pid_s + ")", true},
                {"copiar_superficies_carga", "Copiar superficies de carga (P" + pid_s + ")", true},
                {"Panyo_Borrar", "Borrar paño P" + pid_s, true}
            };
        }
    }

    if (context_menu_3d_.items.empty()) {
        context_menu_3d_.items = {
            {"Nudo_Nuevo", "Nuevo nudo...", true},
            {"Barra_Nueva", "Nueva barra...", true},
            {"Calculo_calcular", "Calcular estructura (F5)", true},
            {"Calculo_esfuerzos3D", "Consulta de resultados 3D...", true},
            {"pilares_armaduras", "Editor Avanzado de Pilares H.A...", true},
            {"pv_ed_editar_todos_portico", "Editor Avanzado de Pórticos de Vigas H.A...", true},
            {"ued_editar", "Editor de Uniones Soldadas y Atornilladas...", true},
            {"Archivo_Guardar", "Guardar obra (.ed3)", true}
        };
    }
    status_bar_text_ = "Menú contextual 3D abierto (" + std::to_string(context_menu_3d_.items.size()) + " opciones).";
    return true;
}

bool AppWindow::execute_context_menu_item(std::size_t index) {
    if (!context_menu_3d_.visible || index >= context_menu_3d_.items.size()) {
        return false;
    }
    const std::string cmd = context_menu_3d_.items[index].command_id;
    const auto target = context_menu_3d_.target_entity;
    context_menu_3d_.visible = false;

    if (target.has_value()) {
        if (target->kind == cad::EntityKind::Barra) {
            const std::uint32_t bid = target->entity_id;
            if (cmd == "Barra_Describir" || cmd == "Barra_DescribirEnrase" ||
                cmd == "Barra_Pandeo" || cmd == "Barra_Flecha_Limite" ||
                cmd == "Carga_barra_nueva_carga") {
                active_receptor_id_ = cmd;
                return open_barra_dialog_for_active_receptor(bid);
            }
            if (cmd == "mar3dbarra_esfuerzos_en_posicion") {
                cursor_lectura_barra_activo_ = true;
                return query_bar_cursor_at_abscissa(bid, 0.5 * obra_.longitud_barra_m(bid)).has_value();
            }
            if (cmd == "pilares_armaduras") {
                return open_editor_pilar_hormigon_dialog(bid, 0);
            }
            if (cmd == "pv_ed_editar_todos_portico") {
                return open_editor_viga_hormigon_dialog(bid, 0);
            }
            if (cmd == "Barra_Borrar") {
                return obra_.delete_barra(bid);
            }
        } else if (target->kind == cad::EntityKind::Nudo) {
            const std::uint32_t nid = target->entity_id;
            if (cmd == "Nudo_Describir_Vinc_Ext" || cmd == "Nudo_Describir_Vinc_Int" ||
                cmd == "Carga_nudo_nueva_carga") {
                active_receptor_id_ = cmd;
                return open_nudo_dialog_for_active_receptor(nid);
            }
            if (cmd == "ued_editar") {
                return open_editor_union_metalica_dialog(nid);
            }
            if (cmd == "Placas_Anclaje_editar") {
                return open_edicion_placa_anclaje_dialog(nid);
            }
            if (cmd == "editar_zapata") {
                return open_edicion_cimentacion_dialog(ModoElementoCimentacionModal::Zapata, nid);
            }
            if (cmd == "Nudo_Borrar") {
                return obra_.delete_nudo(nid, true);
            }
        }
    }
    return execute_command(cmd);
}

std::optional<cad::LecturaCursorBarra3d> AppWindow::query_bar_cursor_at_abscissa(
    std::uint32_t barra_id,
    double abscisa_x_m) {
    if (!obra_.find_barra(barra_id)) {
        return std::nullopt;
    }
    if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
        last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
    }
    const bool es_comb = (dlg_consulta_resultados_3d_.origen_caso() == cad::ModoOrigenDeformada::Combinacion);
    const std::uint32_t caso_id = dlg_consulta_resultados_3d_.caso_o_combinacion_id();
    const auto lectura = cad::ResultsVisualizationEngine::consultar_cursor_barra_en_abscisa(
        obra_, last_solver_summary_, barra_id, abscisa_x_m, caso_id, es_comb);
    last_bar_cursor_reading_ = lectura;

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2);
    oss << "Barra B" << lectura.barra_id
        << " | x = " << lectura.abscisa_x_m << " m (" << (lectura.x_rel * 100.0) << "%)"
        << " | N = " << lectura.n_kn << " kN"
        << ", Ty = " << lectura.ty_kn << " kN"
        << ", Tz = " << lectura.tz_kn << " kN"
        << ", Mt = " << lectura.mt_knm << " kN·m"
        << ", My = " << lectura.my_knm << " kN·m"
        << ", Mz = " << lectura.mz_knm << " kN·m"
        << " | u = (" << lectura.desp_global_mm.x << ", "
        << lectura.desp_global_mm.y << ", " << lectura.desp_global_mm.z << ") mm";
    bar_cursor_tooltip_text_ = oss.str();
    status_bar_text_ = bar_cursor_tooltip_text_;
    return last_bar_cursor_reading_;
}

std::optional<cad::LecturaCursorBarra3d> AppWindow::update_bar_cursor_from_viewport(
    int screen_x,
    int screen_y,
    int viewport_w,
    int viewport_h) {
    const auto* av = mdi_manager_.active_view();
    if (!av || viewport_w <= 0 || viewport_h <= 0 || obra_.estructura().barras.empty()) {
        return std::nullopt;
    }

    // Proyectar cada barra a pantalla y localizar el punto más cercano al cursor (screen_x, screen_y)
    std::uint32_t best_bid = 0;
    double best_px_dist = 28.0; // Radio máximo de captura en píxeles
    double best_t = 0.5;
    double best_len_m = 0.0;

    for (const auto& b : obra_.estructura().barras) {
        const auto* ni = obra_.find_nudo(b.nudo_inicial_id);
        const auto* nf = obra_.find_nudo(b.nudo_final_id);
        if (!ni || !nf) continue;

        const core::Vec3d s0 = av->camera.world_to_screen(ni->pos, viewport_w, viewport_h);
        const core::Vec3d s1 = av->camera.world_to_screen(nf->pos, viewport_w, viewport_h);
        const double dx = s1.x - s0.x;
        const double dy = s1.y - s0.y;
        const double seg_len_sq = dx * dx + dy * dy;
        double t = 0.5;
        if (seg_len_sq > 1e-6) {
            t = ((static_cast<double>(screen_x) - s0.x) * dx +
                 (static_cast<double>(screen_y) - s0.y) * dy) / seg_len_sq;
            t = std::clamp(t, 0.0, 1.0);
        }
        const double cx = s0.x + t * dx;
        const double cy = s0.y + t * dy;
        const double dist_px = std::hypot(static_cast<double>(screen_x) - cx,
                                          static_cast<double>(screen_y) - cy);
        if (dist_px <= best_px_dist) {
            best_px_dist = dist_px;
            best_bid = b.id;
            best_t = t;
            best_len_m = (nf->pos - ni->pos).norm();
        }
    }

    if (best_bid == 0) {
        // Fallback por distancia 3D al punto capturado del cursor
        const core::Vec3d& wpt = drawing_state_.current_cursor_world;
        double best_d3 = 1.25;
        for (const auto& b : obra_.estructura().barras) {
            const auto* ni = obra_.find_nudo(b.nudo_inicial_id);
            const auto* nf = obra_.find_nudo(b.nudo_final_id);
            if (!ni || !nf) continue;
            const core::Vec3d ab = nf->pos - ni->pos;
            const double lsq = ab.norm_sq();
            const double t = (lsq > 1e-12) ? std::clamp((wpt - ni->pos).dot(ab) / lsq, 0.0, 1.0) : 0.5;
            const double d = (wpt - (ni->pos + ab * t)).norm();
            if (d <= best_d3) {
                best_d3 = d;
                best_bid = b.id;
                best_t = t;
                best_len_m = std::sqrt(lsq);
            }
        }
    }

    if (best_bid == 0) {
        return last_bar_cursor_reading_;
    }
    return query_bar_cursor_at_abscissa(best_bid, best_t * best_len_m);
}

// -----------------------------------------------------------------------------
// Fase 16 (A-042 a A-045): Submenús desplegables del Ribbon, Undo/Redo de Obra
// y Diálogos Modales de Rejilla 3D, Pushover N2, Resistencia al Fuego y Cimentación
// -----------------------------------------------------------------------------

bool AppWindow::toggle_ribbon_submenu(std::string_view parent_command_id, int anchor_x, int anchor_y) {
    if (open_ribbon_submenu_.visible && open_ribbon_submenu_.parent_command_id == parent_command_id) {
        open_ribbon_submenu_.visible = false;
        return false;
    }
    const auto* item = ribbon_.find_command(parent_command_id);
    if (!item || item->children.empty()) {
        open_ribbon_submenu_.visible = false;
        return false;
    }
    open_ribbon_submenu_.visible = true;
    open_ribbon_submenu_.parent_command_id = std::string(parent_command_id);
    open_ribbon_submenu_.parent_title = item->label;
    open_ribbon_submenu_.anchor_x = anchor_x;
    open_ribbon_submenu_.anchor_y = anchor_y;
    open_ribbon_submenu_.items = item->children;
    status_bar_text_ = "Submenú desplegable: " + item->label + " (" +
                       std::to_string(item->children.size()) + " opciones).";
    return true;
}

bool AppWindow::execute_ribbon_submenu_item(std::size_t index) {
    if (!open_ribbon_submenu_.visible || index >= open_ribbon_submenu_.items.size()) {
        return false;
    }
    const std::string cmd_id = open_ribbon_submenu_.items[index].id;
    open_ribbon_submenu_.visible = false;
    return execute_command(cmd_id);
}

void AppWindow::push_obra_undo_snapshot(std::string_view description) {
    if (!obra_.abierta()) {
        return;
    }
    io::BinaryWriter writer;
    obra_.write_binary(writer);
    if (obra_undo_snapshots_.size() >= 32) {
        obra_undo_snapshots_.erase(obra_undo_snapshots_.begin());
    }
    obra_undo_snapshots_.push_back({std::string(description), writer.take_buffer()});
    obra_redo_snapshots_.clear();
}

bool AppWindow::undo_last_action() {
    if (!obra_undo_snapshots_.empty()) {
        io::BinaryWriter curr_writer;
        obra_.write_binary(curr_writer);
        const auto snap = std::move(obra_undo_snapshots_.back());
        obra_undo_snapshots_.pop_back();
        obra_redo_snapshots_.push_back({snap.description, curr_writer.take_buffer()});

        io::BinaryReader reader(snap.payload);
        if (obra_.read_binary(reader)) {
            obra_.set_abierta(true);
            picker_.rebuild_index(obra_, build_category_filter());
            status_bar_text_ = "Deshacer (Ctrl+Z): " + snap.description;
            return true;
        }
    }
    if (obra_.undo_redo().can_undo()) {
        const std::string desc = obra_.undo_redo().undo_description();
        if (obra_.undo_redo().undo()) {
            picker_.rebuild_index(obra_, build_category_filter());
            status_bar_text_ = "Deshacer (Ctrl+Z): " + desc;
            return true;
        }
    }
    status_bar_text_ = "Deshacer: no hay operaciones pendientes en la pila.";
    return false;
}

bool AppWindow::redo_last_action() {
    if (!obra_redo_snapshots_.empty()) {
        io::BinaryWriter curr_writer;
        obra_.write_binary(curr_writer);
        const auto snap = std::move(obra_redo_snapshots_.back());
        obra_redo_snapshots_.pop_back();
        obra_undo_snapshots_.push_back({snap.description, curr_writer.take_buffer()});

        io::BinaryReader reader(snap.payload);
        if (obra_.read_binary(reader)) {
            obra_.set_abierta(true);
            picker_.rebuild_index(obra_, build_category_filter());
            status_bar_text_ = "Rehacer (Ctrl+Y): " + snap.description;
            return true;
        }
    }
    if (obra_.undo_redo().can_redo()) {
        const std::string desc = obra_.undo_redo().redo_description();
        if (obra_.undo_redo().redo()) {
            picker_.rebuild_index(obra_, build_category_filter());
            status_bar_text_ = "Rehacer (Ctrl+Y): " + desc;
            return true;
        }
    }
    status_bar_text_ = "Rehacer: no hay operaciones pendientes en la pila.";
    return false;
}

bool AppWindow::open_rejilla_trabajo_dialog() {
    dlg_rejilla_trabajo_.load_from_obra(obra_);
    active_modal_ = ActiveModalDialog::RejillaTrabajo;
    status_bar_text_ = "Configuración de Rejilla 3D: " + dlg_rejilla_trabajo_.resumen_lineas();
    return true;
}

bool AppWindow::confirm_rejilla_trabajo_dialog() {
    if (active_modal_ != ActiveModalDialog::RejillaTrabajo) {
        return false;
    }
    push_obra_undo_snapshot("Editar Rejilla 3D");
    const bool ok = dlg_rejilla_trabajo_.apply_to_obra(obra_);
    active_modal_ = ActiveModalDialog::None;
    status_bar_text_ = "Rejilla 3D actualizada: " + dlg_rejilla_trabajo_.resumen_lineas();
    return ok;
}

bool AppWindow::open_pushover_capacidad_dialog() {
    if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
        last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
    }
    dlg_pushover_capacidad_.sync_and_calculate(obra_, last_solver_summary_);
    active_modal_ = ActiveModalDialog::PushoverCapacidad;
    status_bar_text_ = dlg_pushover_capacidad_.diagnostico_en_vivo();
    return true;
}

bool AppWindow::confirm_pushover_capacidad_dialog() {
    if (active_modal_ != ActiveModalDialog::PushoverCapacidad) {
        return false;
    }
    dlg_pushover_capacidad_.sync_and_calculate(obra_, last_solver_summary_);
    active_modal_ = ActiveModalDialog::None;
    status_bar_text_ = "Análisis Pushover N2 confirmado: " + dlg_pushover_capacidad_.diagnostico_en_vivo();
    return true;
}

bool AppWindow::open_resistencia_fuego_dialog(std::uint32_t barra_id) {
    dlg_resistencia_fuego_.load_from_obra(obra_, barra_id);
    active_modal_ = ActiveModalDialog::ResistenciaFuego;
    status_bar_text_ = "Configuración de Resistencia al Fuego (" +
                       dlg_resistencia_fuego_.clase_resistencia() + " — " +
                       dlg_resistencia_fuego_.tipo_revestimiento() + ")";
    return true;
}

bool AppWindow::confirm_resistencia_fuego_dialog() {
    if (active_modal_ != ActiveModalDialog::ResistenciaFuego) {
        return false;
    }
    push_obra_undo_snapshot("Configurar Resistencia al Fuego");
    const bool ok = dlg_resistencia_fuego_.apply_to_obra(obra_);
    active_modal_ = ActiveModalDialog::None;
    status_bar_text_ = "Resistencia al fuego aplicada (" +
                       dlg_resistencia_fuego_.clase_resistencia() + ", " +
                       std::to_string(dlg_resistencia_fuego_.caras_expuestas()) + " caras, " +
                       dlg_resistencia_fuego_.tipo_revestimiento() + ").";
    return ok;
}

bool AppWindow::open_opciones_cimentacion_dialog(std::size_t tab_index) {
    if (last_foundation_model_.zapatas.empty() && last_foundation_model_.encepados.empty() &&
        !obra_.estructura().nudos.empty()) {
        last_foundation_model_ = foundation::FoundationEngine::generate_automatic_foundation(
            obra_, &last_solver_summary_, false, true);
    }
    dlg_opciones_cimentacion_.load_from_model(obra_, last_foundation_model_);
    dlg_opciones_cimentacion_.set_active_tab_index(tab_index);
    active_modal_ = ActiveModalDialog::OpcionesCimentacion;
    status_bar_text_ = "Opciones y Tablas de Armado de Cimentación abiertas.";
    return true;
}

bool AppWindow::confirm_opciones_cimentacion_dialog() {
    if (active_modal_ != ActiveModalDialog::OpcionesCimentacion) {
        return false;
    }
    push_obra_undo_snapshot("Opciones de Cimentación");
    const bool ok = dlg_opciones_cimentacion_.apply_to_model(obra_, last_foundation_model_);
    active_modal_ = ActiveModalDialog::None;
    status_bar_text_ = "Opciones de cimentación aplicadas y comprobación actualizada.";
    return ok;
}

std::size_t AppWindow::apply_polygonal_limits_to_footings() {
    if (last_foundation_model_.zapatas.empty() && !obra_.estructura().nudos.empty()) {
        last_foundation_model_ = foundation::FoundationEngine::generate_automatic_foundation(
            obra_, &last_solver_summary_, false, true);
    }
    last_foundation_model_.limites = obra_.cimentacion().limites;
    std::size_t clipped_count = 0;
    for (auto& zp : last_foundation_model_.zapatas) {
        auto poly = foundation::FoundationEngine::build_footing_rectangle_polygon(zp);
        const double orig_area = foundation::FoundationEngine::compute_polygon_area_m2(poly);
        for (const auto& lim : obra_.cimentacion().limites) {
            if (lim.vertices.size() >= 3) {
                auto clipped = foundation::FoundationEngine::clip_polygon_against_limit(poly, lim);
                if (clipped.size() >= 3) {
                    poly = std::move(clipped);
                }
            }
        }
        const double new_area = foundation::FoundationEngine::compute_polygon_area_m2(poly);
        zp.contorno_recortado_planta_m = std::move(poly);
        if (new_area + 1e-4 < orig_area) {
            ++clipped_count;
        }
    }
    foundation::FoundationEngine::check_all_foundation(last_foundation_model_, obra_.datos_generales());
    last_foundation_model_.medicion = foundation::FoundationEngine::compute_foundation_takeoff(last_foundation_model_);
    return clipped_count;
}

// -----------------------------------------------------------------------------
// Fase 17 (A-046): Selección por Rectángulo Ventana/Captura en Lienzo 3D
// (`CadPicker::select_box`) y Operaciones por Lotes sobre Selección Múltiple
// -----------------------------------------------------------------------------

void AppWindow::clear_selection() noexcept {
    selected_entities_.clear();
    selection_box_state_.dragging = false;
}

bool AppWindow::is_entity_selected(cad::EntityKind kind, std::uint32_t entity_id) const noexcept {
    for (const auto& h : selected_entities_) {
        if (h.kind == kind && h.entity_id == entity_id) {
            return true;
        }
    }
    return false;
}

std::vector<std::uint32_t> AppWindow::selected_entity_ids(cad::EntityKind kind) const {
    std::vector<std::uint32_t> ids;
    for (const auto& h : selected_entities_) {
        if (h.kind == kind) {
            ids.push_back(h.entity_id);
        }
    }
    return ids;
}

void AppWindow::begin_selection_box(int screen_x, int screen_y) noexcept {
    selection_box_state_.dragging = true;
    selection_box_state_.start_x = screen_x;
    selection_box_state_.start_y = screen_y;
    selection_box_state_.current_x = screen_x;
    selection_box_state_.current_y = screen_y;
}

void AppWindow::update_selection_box(int screen_x, int screen_y) noexcept {
    if (!selection_box_state_.dragging) {
        return;
    }
    selection_box_state_.current_x = screen_x;
    selection_box_state_.current_y = screen_y;
    const bool is_window = (selection_box_state_.effective_mode() == cad::SelectionBoxMode::WindowInside);
    status_bar_text_ = std::string("Rectángulo de selección: ") +
                       (is_window ? "VENTANA (azul continuo — interior completo)"
                                  : "CAPTURA (verde discontinuo — cruce o interior)");
}

std::size_t AppWindow::finish_selection_box(
    int screen_x, int screen_y, int viewport_w, int viewport_h, bool additive) {
    selection_box_state_.current_x = screen_x;
    selection_box_state_.current_y = screen_y;
    const int sx0 = selection_box_state_.start_x;
    const int sy0 = selection_box_state_.start_y;
    selection_box_state_.dragging = false;

    if (std::abs(screen_x - sx0) < 4 && std::abs(screen_y - sy0) < 4) {
        return selected_entities_.size();
    }
    const std::size_t count = select_entities_in_box(
        static_cast<double>(sx0),
        static_cast<double>(sy0),
        static_cast<double>(screen_x),
        static_cast<double>(screen_y),
        viewport_w,
        viewport_h,
        cad::SelectionBoxMode::AutoByDragDirection,
        additive);

    if (!active_receptor_id_.empty() && !selected_entities_.empty()) {
        apply_active_tool_to_current_selection();
    }
    return count;
}

std::size_t AppWindow::select_entities_in_box(
    double x0_px, double y0_px, double x1_px, double y1_px,
    int viewport_w, int viewport_h,
    cad::SelectionBoxMode mode,
    bool additive) {
    const auto* av = mdi_manager_.active_view();
    if (!av || viewport_w <= 0 || viewport_h <= 0) {
        return 0;
    }
    const auto cat_filter = build_category_filter();
    picker_.rebuild_index(obra_, cat_filter);
    auto hits = picker_.select_box(
        obra_, x0_px, y0_px, x1_px, y1_px,
        av->camera, viewport_w, viewport_h, mode, cat_filter);

    if (!additive) {
        selected_entities_ = std::move(hits);
    } else {
        for (const auto& h : hits) {
            if (!is_entity_selected(h.kind, h.entity_id)) {
                selected_entities_.push_back(h);
            }
        }
    }

    const std::size_t n_nudos = selected_entity_ids(cad::EntityKind::Nudo).size();
    const std::size_t n_barras = selected_entity_ids(cad::EntityKind::Barra).size();
    const std::size_t n_laminas = selected_entity_ids(cad::EntityKind::Lamina).size();
    const std::size_t n_panyos = selected_entity_ids(cad::EntityKind::Panyo).size();
    const bool is_win = (mode == cad::SelectionBoxMode::WindowInside) ||
                        (mode == cad::SelectionBoxMode::AutoByDragDirection && x1_px >= x0_px);
    status_bar_text_ = std::string(is_win ? "Selección por Ventana: " : "Selección por Captura: ") +
                       std::to_string(selected_entities_.size()) + " entidades (" +
                       std::to_string(n_nudos) + " nudos, " +
                       std::to_string(n_barras) + " barras, " +
                       std::to_string(n_laminas) + " láminas, " +
                       std::to_string(n_panyos) + " paños).";
    return selected_entities_.size();
}

std::size_t AppWindow::delete_selected_entities() {
    if (selected_entities_.empty()) {
        return 0;
    }
    push_obra_undo_snapshot("Borrar elementos seleccionados");
    std::size_t deleted = 0;
    const auto lam_ids = selected_entity_ids(cad::EntityKind::Lamina);
    const auto pan_ids = selected_entity_ids(cad::EntityKind::Panyo);
    const auto bar_ids = selected_entity_ids(cad::EntityKind::Barra);
    const auto nud_ids = selected_entity_ids(cad::EntityKind::Nudo);

    for (std::uint32_t lid : lam_ids) {
        if (obra_.delete_lamina(lid)) ++deleted;
    }
    for (std::uint32_t pid : pan_ids) {
        if (obra_.delete_panyo(pid)) ++deleted;
    }
    for (std::uint32_t bid : bar_ids) {
        if (obra_.delete_barra(bid)) ++deleted;
    }
    for (std::uint32_t nid : nud_ids) {
        if (obra_.delete_nudo(nid, true)) ++deleted;
    }
    selected_entities_.clear();
    picker_.rebuild_index(obra_, build_category_filter());
    status_bar_text_ = "Borrado por lotes completado: " + std::to_string(deleted) + " entidades eliminadas.";
    return deleted;
}

bool AppWindow::create_partial_3d_view_from_selection() {
    std::vector<std::uint32_t> bar_ids = selected_entity_ids(cad::EntityKind::Barra);
    if (bar_ids.empty() && !obra_.estructura().barras.empty()) {
        for (const auto& b : obra_.estructura().barras) {
            bar_ids.push_back(b.id);
        }
    }
    if (bar_ids.empty()) {
        status_bar_text_ = "Vista 3D de selección: no hay barras seleccionadas.";
        return false;
    }
    const std::string title = "Vista 3D Selección (" + std::to_string(bar_ids.size()) + " barras)";
    const auto vid = mdi_manager_.create_view_3d(title, true, bar_ids);
    if (auto* av = mdi_manager_.find_view_mut(vid)) {
        av->camera.zoom_extents(obra_.bounding_box(), av->rect.width, av->rect.height);
    }
    status_bar_text_ = "Vista 3D parcial creada (ID " + std::to_string(vid) + "): " +
                       std::to_string(bar_ids.size()) + " barras filtradas.";
    return true;
}

std::string AppWindow::generate_selected_elements_report_text() {
    auto nud_ids = selected_entity_ids(cad::EntityKind::Nudo);
    auto bar_ids = selected_entity_ids(cad::EntityKind::Barra);
    auto lam_ids = selected_entity_ids(cad::EntityKind::Lamina);
    if (nud_ids.empty() && bar_ids.empty() && lam_ids.empty()) {
        for (const auto& n : obra_.estructura().nudos) nud_ids.push_back(n.id);
        for (const auto& b : obra_.estructura().barras) bar_ids.push_back(b.id);
        for (const auto& l : obra_.estructura().laminas) lam_ids.push_back(l.id);
    }

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2);
    oss << "=== LISTADO DE ELEMENTOS SELECCIONADOS — OBRA " << obra_.datos_generales().clave << ".ed3 ===\n";
    oss << "Nudos seleccionados (" << nud_ids.size() << "):\n";
    for (std::uint32_t nid : nud_ids) {
        if (const auto* n = obra_.find_nudo(nid)) {
            oss << "  - Nudo " << referencias_lienzo_3d_.prefijo_nudos << n->id
                << ": (" << n->pos.x << ", " << n->pos.y << ", " << n->pos.z << ") m | Vinc: "
                << DialogoVinculacionExteriorNudo::nombre_tipo(n->vinc_ext) << "\n";
        }
    }
    oss << "\nBarras seleccionadas (" << bar_ids.size() << "):\n";
    for (std::uint32_t bid : bar_ids) {
        if (const auto* b = obra_.find_barra(bid)) {
            oss << "  - Barra " << referencias_lienzo_3d_.prefijo_barras << b->id
                << " (N" << b->nudo_inicial_id << " -> N" << b->nudo_final_id << "): "
                << b->perfil << " | " << b->material
                << " | L = " << obra_.longitud_barra_m(b->id) << " m"
                << " | β_xy = " << b->pandeo.beta_xy << ", β_xz = " << b->pandeo.beta_xz << "\n";
        }
    }
    oss << "\nLáminas MEF seleccionadas (" << lam_ids.size() << "):\n";
    for (std::uint32_t lid : lam_ids) {
        if (const auto* l = obra_.find_lamina(lid)) {
            oss << "  - Lámina L" << l->id << ": e = " << (l->espesor_m * 100.0) << " cm | "
                << l->material << " | Vértices = " << l->vertices.size() << "\n";
        }
    }
    last_exported_payload_ = oss.str();
    status_bar_text_ = "Listado de elementos seleccionados generado (" +
                       std::to_string(nud_ids.size() + bar_ids.size() + lam_ids.size()) + " elementos).";
    return last_exported_payload_;
}

std::string AppWindow::export_selected_elements_csv() {
    auto nud_ids = selected_entity_ids(cad::EntityKind::Nudo);
    auto bar_ids = selected_entity_ids(cad::EntityKind::Barra);
    auto lam_ids = selected_entity_ids(cad::EntityKind::Lamina);
    if (nud_ids.empty() && bar_ids.empty() && lam_ids.empty()) {
        for (const auto& n : obra_.estructura().nudos) nud_ids.push_back(n.id);
        for (const auto& b : obra_.estructura().barras) bar_ids.push_back(b.id);
        for (const auto& l : obra_.estructura().laminas) lam_ids.push_back(l.id);
    }

    std::ostringstream csv;
    csv << std::fixed << std::setprecision(3);
    csv << "TIPO;ID;REFERENCIA;PERFIL_O_ESPESOR;MATERIAL;X_O_NUDO_INI;Y_O_NUDO_FIN;Z_O_LONGITUD_M\n";
    for (std::uint32_t nid : nud_ids) {
        if (const auto* n = obra_.find_nudo(nid)) {
            csv << "NUDO;" << n->id << ";" << referencias_lienzo_3d_.prefijo_nudos << n->id << ";"
                << DialogoVinculacionExteriorNudo::nombre_tipo(n->vinc_ext) << ";-;"
                << n->pos.x << ";" << n->pos.y << ";" << n->pos.z << "\n";
        }
    }
    for (std::uint32_t bid : bar_ids) {
        if (const auto* b = obra_.find_barra(bid)) {
            csv << "BARRA;" << b->id << ";" << referencias_lienzo_3d_.prefijo_barras << b->id << ";"
                << b->perfil << ";" << b->material << ";N" << b->nudo_inicial_id
                << ";N" << b->nudo_final_id << ";" << obra_.longitud_barra_m(b->id) << "\n";
        }
    }
    for (std::uint32_t lid : lam_ids) {
        if (const auto* l = obra_.find_lamina(lid)) {
            csv << "LAMINA;" << l->id << ";L" << l->id << ";" << l->espesor_m << ";"
                << l->material << ";V=" << l->vertices.size() << ";-;"
                << model::ShellElementEngine::calcular_area_poligono_3d(l->vertices) << "\n";
        }
    }
    last_exported_payload_ = csv.str();
    status_bar_text_ = "CSV de elementos seleccionados exportado (" +
                       std::to_string(last_exported_payload_.size()) + " bytes).";
    return last_exported_payload_;
}

bool AppWindow::apply_active_tool_to_current_selection() {
    if (selected_entities_.empty() || active_receptor_id_.empty()) {
        return false;
    }
    const std::string& tool = active_receptor_id_;
    const auto nud_ids = selected_entity_ids(cad::EntityKind::Nudo);
    const auto bar_ids = selected_entity_ids(cad::EntityKind::Barra);
    const auto lam_ids = selected_entity_ids(cad::EntityKind::Lamina);
    const auto pan_ids = selected_entity_ids(cad::EntityKind::Panyo);

    if (tool == "Barra_Borrar" && !bar_ids.empty()) {
        push_obra_undo_snapshot("Borrar barras seleccionadas");
        std::size_t n_del = 0;
        for (std::uint32_t bid : bar_ids) {
            if (obra_.delete_barra(bid)) ++n_del;
        }
        selected_entities_.erase(
            std::remove_if(selected_entities_.begin(), selected_entities_.end(),
                           [](const cad::PickHit& h) { return h.kind == cad::EntityKind::Barra; }),
            selected_entities_.end());
        picker_.rebuild_index(obra_, build_category_filter());
        status_bar_text_ = "Borradas por lotes " + std::to_string(n_del) + " barras seleccionadas.";
        return n_del > 0;
    }
    if (tool == "Nudo_Borrar" && !nud_ids.empty()) {
        push_obra_undo_snapshot("Borrar nudos seleccionados");
        std::size_t n_del = 0;
        for (std::uint32_t nid : nud_ids) {
            if (obra_.delete_nudo(nid, true)) ++n_del;
        }
        selected_entities_.clear();
        picker_.rebuild_index(obra_, build_category_filter());
        status_bar_text_ = "Borrados por lotes " + std::to_string(n_del) + " nudos seleccionados.";
        return n_del > 0;
    }
    if ((tool == "lamef_borrar" || tool == "Lamina_Borrar") && !lam_ids.empty()) {
        push_obra_undo_snapshot("Borrar láminas seleccionadas");
        std::size_t n_del = 0;
        for (std::uint32_t lid : lam_ids) {
            if (obra_.delete_lamina(lid)) ++n_del;
        }
        selected_entities_.clear();
        status_bar_text_ = "Borradas por lotes " + std::to_string(n_del) + " láminas seleccionadas.";
        return n_del > 0;
    }
    if (tool == "Barra_Agrupar" && bar_ids.size() >= 2) {
        push_obra_undo_snapshot("Agrupar barras seleccionadas");
        const auto ag_id = obra_.agrupar_barras(bar_ids);
        status_bar_text_ = "Agrupación #" + std::to_string(ag_id) + " creada con " +
                           std::to_string(bar_ids.size()) + " barras seleccionadas.";
        return ag_id != 0;
    }
    if (tool == "Barra_CrearPieza" && !bar_ids.empty()) {
        push_obra_undo_snapshot("Crear pieza con barras seleccionadas");
        const auto pz_id = obra_.crear_pieza(bar_ids);
        status_bar_text_ = "Pieza #" + std::to_string(pz_id) + " creada con " +
                           std::to_string(bar_ids.size()) + " barras seleccionadas.";
        return pz_id != 0;
    }
    if (tool == "Barra_Crear_grupo_flecha" && !bar_ids.empty()) {
        push_obra_undo_snapshot("Crear grupo de flecha con barras seleccionadas");
        const auto gf_id = obra_.crear_grupo_flecha(bar_ids);
        status_bar_text_ = "Grupo de flecha #" + std::to_string(gf_id) + " creado con " +
                           std::to_string(bar_ids.size()) + " barras seleccionadas.";
        return gf_id != 0;
    }
    if (tool == "Obra_Vista3DSeleccionPiezas") {
        return create_partial_3d_view_from_selection();
    }
    if (tool == "Obra_ListadoElementosSeleccionados") {
        generate_selected_elements_report_text();
        return true;
    }
    if (tool == "Obra_ExportacionCSVElementosSeleccionados") {
        export_selected_elements_csv();
        return true;
    }
    if (!bar_ids.empty() &&
        (tool == "Barra_rotulas_plasticas" || tool == "PO_rotulas" ||
         tool == "PO_asignar_rotulas" || tool == "PO_comp_rotulas")) {
        return open_cuadros_tirantes_rotulas_dialog(1);
    }
    if (!bar_ids.empty() &&
        (tool == "Barra_Tirantes" || tool == "Barra_EmparejarArriostramientos")) {
        return open_cuadros_tirantes_rotulas_dialog(0);
    }
    if (!bar_ids.empty() &&
        (tool == "Barra_Describir" || tool == "Barra_DescribirMaterial" ||
         tool == "Barra_DescribirEnrase" || tool == "Barra_Pandeo" ||
         tool == "Barra_Pandeo_Lateral" || tool == "Barra_Flecha_Limite" ||
         tool == "Barra_Articular" || tool == "Barra_Empotramiento_Extremos_Pieza" ||
         tool == "Carga_barra_nueva_carga" || tool == "Carga_barra_editar_carga" ||
         tool == "Editar_hipotesis_cargas_barras")) {
        return open_barra_dialog_for_active_receptor(bar_ids.front());
    }
    if (!nud_ids.empty() &&
        (tool == "Nudo_Describir_Vinc_Ext" || tool == "Nudo_Describir_Vinc_Int" ||
         tool == "Carga_nudo_nueva_carga" || tool == "Carga_nudo_editar_carga" ||
         tool == "Carga_nudo_desp_y_giros_prescritos" || tool == "Editar_hipotesis_carga_nudo")) {
        return open_nudo_dialog_for_active_receptor(nud_ids.front());
    }
    if (!lam_ids.empty() &&
        (tool == "lamef_desc_seccion" || tool == "lamef_material" || tool == "lamef_enrase" ||
         tool == "lamef_vinc_int_aristas" || tool == "lamef_vinc_ext_aristas" ||
         tool == "lamef_bandas_integracion" || tool == "lamef_edfrig" ||
         tool == "lamef_discretizacion" || tool == "nueva_carga_lamina" ||
         tool == "editar_carga_lamina" || tool == "editar_hipotesis_cargas_laminas")) {
        return open_lamina_dialog_for_active_receptor(lam_ids.front());
    }
    if (!bar_ids.empty() && tool == "activar_desactivar_cargas_superf_barra") {
        push_obra_undo_snapshot("Activar/desactivar reparto superficial en barras seleccionadas");
        std::size_t toggled = 0;
        for (std::uint32_t bid : bar_ids) {
            const auto* bp = obra_.find_barra(bid);
            if (!bp) continue;
            for (const auto& pan : obra_.estructura().panyos) {
                model::Panyo3d probe = pan;
                probe.barras_excluidas_reparto.clear();
                probe.barras_activas_reparto.clear();
                probe.tipo_reparto = model::TipoRepartoPanyo::BidireccionalIsotropo;
                if (model::PanelLoadDistributionEngine::es_barra_candidata_portante_en_panyo(
                        probe, *bp, obra_.estructura().nudos, 0.25)) {
                    obra_.activar_desactivar_carga_superficial_barra(pan.id, bid);
                    ++toggled;
                }
            }
        }
        if (toggled > 0) {
            obra_.actualizar_reparto_cargas_panyos_a_barras();
            status_bar_text_ = "Reparto superficial conmutado en " + std::to_string(bar_ids.size()) + " barra(s) seleccionada(s).";
            return true;
        }
    }
    if (!pan_ids.empty() &&
        (tool == "editar_panyo" || tool == "nueva_superficie_carga" || tool == "editar_superficie_carga" ||
         tool == "Editar_hipotesis_superficie_carga")) {
        return open_panyo_dialog_for_active_receptor(pan_ids.front());
    }
    return false;
}

// -----------------------------------------------------------------------------
// Fase 17 (A-047): Apertura y confirmación de Propiedades de Lámina MEF y
// Biblioteca de Perfiles / Catálogos de Fabricante
// -----------------------------------------------------------------------------

bool AppWindow::open_propiedades_lamina_mef_dialog(std::uint32_t lamina_id) {
    std::vector<std::uint32_t> target_ids = selected_entity_ids(cad::EntityKind::Lamina);
    if (lamina_id != 0 && std::find(target_ids.begin(), target_ids.end(), lamina_id) == target_ids.end()) {
        target_ids.insert(target_ids.begin(), lamina_id);
    }
    dlg_propiedades_lamina_mef_.load_from_lamina(obra_, lamina_id, target_ids);
    active_modal_ = ActiveModalDialog::PropiedadesLaminaMef;
    status_bar_text_ = dlg_propiedades_lamina_mef_.resumen_diagnostico();
    return true;
}

bool AppWindow::confirm_propiedades_lamina_mef_dialog() {
    if (active_modal_ != ActiveModalDialog::PropiedadesLaminaMef) {
        return false;
    }
    push_obra_undo_snapshot("Propiedades de Lámina MEF");
    const bool ok = dlg_propiedades_lamina_mef_.apply_to_obra(
        obra_,
        drawing_state_.active_shell_thickness_m,
        drawing_state_.active_shell_material);
    active_modal_ = ActiveModalDialog::None;
    status_bar_text_ = "Lámina(s) MEF actualizada(s): " + dlg_propiedades_lamina_mef_.resumen_diagnostico();
    return ok;
}

bool AppWindow::open_biblioteca_perfiles_dialog(bool focus_catalogos) {
    dlg_biblioteca_perfiles_.load_from_obra(obra_);
    if (focus_catalogos) {
        dlg_biblioteca_perfiles_.set_catalogo_fabricante_activo_index(0);
    }
    active_modal_ = ActiveModalDialog::BibliotecaPerfiles;
    status_bar_text_ = dlg_biblioteca_perfiles_.ultimo_mensaje_estado();
    return true;
}

bool AppWindow::confirm_biblioteca_perfiles_dialog() {
    if (active_modal_ != ActiveModalDialog::BibliotecaPerfiles) {
        return false;
    }
    active_modal_ = ActiveModalDialog::None;
    status_bar_text_ = dlg_biblioteca_perfiles_.ultimo_mensaje_estado();
    return true;
}

// -----------------------------------------------------------------------------
// Fase 17 (A-048): Reproductor de Animación en Tiempo Real de Deformada 3D /
// Modos Sísmicos / Modos de Pandeo (`WM_TIMER`) y Gestión de Capas/Referencias
// -----------------------------------------------------------------------------

const cad::EscenaDeformada3d& AppWindow::active_animated_deformed_scene() const noexcept {
    return last_deformed_scene_;
}

void AppWindow::start_deformed_animation() {
    if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
        last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
    }
    if (last_deformed_scene_.barras_deformadas.empty() && !obra_.estructura().barras.empty()) {
        last_deformed_scene_ = cad::ResultsVisualizationEngine::generar_deformada_3d(
            obra_,
            last_solver_summary_,
            dlg_consulta_resultados_3d_.origen_caso(),
            dlg_consulta_resultados_3d_.caso_o_combinacion_id(),
            dlg_consulta_resultados_3d_.componente_color_deformada(),
            dlg_consulta_resultados_3d_.factor_escala_deformada());
    }
    if (base_deformed_scene_for_anim_.barras_deformadas.empty() ||
        base_deformed_scene_for_anim_.barras_deformadas.size() != last_deformed_scene_.barras_deformadas.size() ||
        base_deformed_scene_for_anim_.origen != last_deformed_scene_.origen ||
        base_deformed_scene_for_anim_.caso_o_modo_id != last_deformed_scene_.caso_o_modo_id) {
        base_deformed_scene_for_anim_ = cad::ResultsVisualizationEngine::generar_deformada_3d(
            obra_,
            last_solver_summary_,
            last_deformed_scene_.origen,
            last_deformed_scene_.caso_o_modo_id,
            last_deformed_scene_.componente_color,
            last_deformed_scene_.factor_escala_desplazamientos);
    }
    animation_player_.playing = true;
    if (!base_deformed_scene_for_anim_.barras_deformadas.empty()) {
        last_deformed_scene_ = base_deformed_scene_for_anim_.generar_fotograma_animacion(animation_player_.phase_rad);
    }
    status_bar_text_ = "Animación armónica 3D en reproducción (" + base_deformed_scene_for_anim_.titulo_caso + ").";
}

void AppWindow::pause_deformed_animation() noexcept {
    animation_player_.playing = false;
    status_bar_text_ = "Animación armónica 3D en pausa (fase = " +
                       FormatDoubleCompact(animation_player_.phase_rad * 180.0 / core::kPi, 1) + "°).";
}

void AppWindow::toggle_deformed_animation() {
    if (animation_player_.playing) {
        pause_deformed_animation();
    } else {
        start_deformed_animation();
    }
}

void AppWindow::step_deformed_animation(double delta_phase_rad) {
    if (base_deformed_scene_for_anim_.barras_deformadas.empty()) {
        start_deformed_animation();
    }
    constexpr double kTwoPi = 2.0 * 3.14159265358979323846;
    animation_player_.phase_rad = std::fmod(animation_player_.phase_rad + delta_phase_rad, kTwoPi);
    if (animation_player_.phase_rad < 0.0) {
        animation_player_.phase_rad += kTwoPi;
    }
    ++animation_player_.frame_counter;
    if (!base_deformed_scene_for_anim_.barras_deformadas.empty()) {
        last_deformed_scene_ = base_deformed_scene_for_anim_.generar_fotograma_animacion(animation_player_.phase_rad);
    }
    status_bar_text_ = "Fotograma de animación #" + std::to_string(animation_player_.frame_counter) +
                       " (fase = " + FormatDoubleCompact(animation_player_.phase_rad * 180.0 / core::kPi, 1) +
                       "°, factor sin(ωt) = " + FormatDoubleCompact(std::sin(animation_player_.phase_rad), 3) +
                       ", u_inst = " + FormatDoubleCompact(last_deformed_scene_.desplazamiento_maximo_mm, 2) + " mm).";
}

void AppWindow::advance_deformed_animation_dt(double dt_seconds) {
    if (!animation_player_.playing) {
        return;
    }
    const double dphi = animation_player_.angular_speed_rad_s * animation_player_.speed_multiplier * std::max(0.001, dt_seconds);
    step_deformed_animation(dphi);
}

void AppWindow::set_deformed_animation_speed(double multiplier) noexcept {
    animation_player_.speed_multiplier = std::clamp(multiplier, 0.10, 8.0);
}

bool AppWindow::open_gestion_capas_referencias_dialog() {
    dlg_gestion_capas_referencias_.load_from_obra(obra_, docking_, referencias_lienzo_3d_);
    active_modal_ = ActiveModalDialog::GestionCapasReferencias;
    status_bar_text_ = dlg_gestion_capas_referencias_.resumen_estado();
    return true;
}

bool AppWindow::confirm_gestion_capas_referencias_dialog() {
    if (active_modal_ != ActiveModalDialog::GestionCapasReferencias) {
        return false;
    }
    push_obra_undo_snapshot("Gestión de Capas y Referencias 3D");
    const bool ok = dlg_gestion_capas_referencias_.apply_to_obra(obra_, docking_, referencias_lienzo_3d_);
    picker_.rebuild_index(obra_, build_category_filter());
    active_modal_ = ActiveModalDialog::None;
    status_bar_text_ = "Capas y referencias 3D actualizadas: " + dlg_gestion_capas_referencias_.resumen_estado();
    return ok;
}

// -----------------------------------------------------------------------------
// Fase 18 (A-049, A-050, A-051): Proyección 2D/3D de Etiquetas en Lienzo OpenGL,
// Diálogos Modales de Niveles/Plantas, Cuadros de Tirantes/Rótulas y Compositor de Planos
// -----------------------------------------------------------------------------

void AppWindow::set_representar_usando_colores_capas(bool enabled) noexcept {
    docking_.panel_capas().representar_usando_colores_capas = enabled;
    dlg_gestion_capas_referencias_.set_representar_usando_colores_capas(enabled);
}

std::vector<ProjectedViewportLabel2d> AppWindow::build_projected_viewport_labels(
    int viewport_w, int viewport_h) const {
    std::vector<ProjectedViewportLabel2d> labels;
    if (!obra_.abierta() || viewport_w <= 0 || viewport_h <= 0) {
        last_projected_viewport_labels_.clear();
        return labels;
    }

    const auto* av = mdi_manager_.active_view();
    const cad::Camera3d default_cam{};
    const cad::Camera3d& cam = av ? av->camera : default_cam;
    const auto cat_filter = build_category_filter();
    const auto& refs = referencias_lienzo_3d_;
    const bool use_layer_col = representar_usando_colores_capas();

    auto resolve_layer_rgb = [&](std::uint32_t capa_id, std::uint32_t fallback_rgb) -> std::uint32_t {
        if (use_layer_col) {
            if (const auto* c = obra_.find_capa(capa_id)) {
                return c->color_rgb;
            }
        }
        return fallback_rgb;
    };

    // 1. Etiquetas de Nudos (`N1`, `N2`...)
    if (refs.mostrar_numeracion_nudos) {
        for (const auto& n : obra_.estructura().nudos) {
            if (!cad::CadPicker::is_nudo_visible(obra_, n, cat_filter)) continue;
            const core::Vec3d scr = cam.project_to_screen(n.pos, viewport_w, viewport_h);
            if (scr.z < -1.0 || scr.z > 1.0) continue;
            ProjectedViewportLabel2d lbl{};
            lbl.kind = cad::EntityKind::Nudo;
            lbl.entity_id = n.id;
            lbl.world_pos = n.pos;
            lbl.screen_x = static_cast<int>(std::round(scr.x)) + 6;
            lbl.screen_y = static_cast<int>(std::round(scr.y)) - 14;
            lbl.ndc_depth_z = scr.z;
            lbl.text = n.referencia.empty()
                           ? (refs.prefijo_nudos + std::to_string(n.id))
                           : n.referencia;
            lbl.color_rgb = resolve_layer_rgb(n.capa_id, 0x1D4ED8);
            labels.push_back(std::move(lbl));
        }
    }

    // 2. Etiquetas de Barras, Pilares y Vigas (`B1`, `P1`, `V-1`, `IPE 200`, `L = 6.00 m`)
    if (refs.mostrar_numeracion_barras || refs.mostrar_perfil_barras ||
        refs.mostrar_longitud_barras || refs.mostrar_etiquetas_pilares_vigas) {
        for (const auto& b : obra_.estructura().barras) {
            if (!cad::CadPicker::is_barra_visible(obra_, b, cat_filter)) continue;
            const auto* ni = obra_.find_nudo(b.nudo_inicial_id);
            const auto* nf = obra_.find_nudo(b.nudo_final_id);
            if (!ni || !nf) continue;

            const core::Vec3d mid = 0.5 * (ni->pos + nf->pos);
            const core::Vec3d scr = cam.project_to_screen(mid, viewport_w, viewport_h);
            if (scr.z < -1.0 || scr.z > 1.0) continue;

            std::string txt;
            if (refs.mostrar_etiquetas_pilares_vigas &&
                b.tipo_estructural == model::TipoBarraEstructural::ColumnaPilar) {
                txt = refs.prefijo_pilares + std::to_string(b.id);
            } else if (refs.mostrar_etiquetas_pilares_vigas &&
                       b.tipo_estructural == model::TipoBarraEstructural::Viga) {
                txt = refs.prefijo_vigas + std::to_string(b.id);
            } else if (refs.mostrar_numeracion_barras) {
                txt = refs.prefijo_barras + std::to_string(b.id);
            }

            if (refs.mostrar_numeracion_barras &&
                refs.mostrar_etiquetas_pilares_vigas &&
                (b.tipo_estructural == model::TipoBarraEstructural::ColumnaPilar ||
                 b.tipo_estructural == model::TipoBarraEstructural::Viga)) {
                txt += " (" + refs.prefijo_barras + std::to_string(b.id) + ")";
            }

            if (refs.mostrar_perfil_barras && !b.perfil.empty()) {
                if (!txt.empty()) txt += " ";
                txt += "[" + b.perfil + "]";
            }
            if (refs.mostrar_longitud_barras) {
                const double len_m = (nf->pos - ni->pos).norm();
                std::ostringstream loss;
                loss << std::fixed << std::setprecision(2) << "L = " << len_m << " m";
                if (!txt.empty()) txt += " ";
                txt += "(" + loss.str() + ")";
            }

            if (!txt.empty()) {
                ProjectedViewportLabel2d lbl{};
                lbl.kind = cad::EntityKind::Barra;
                lbl.entity_id = b.id;
                lbl.world_pos = mid;
                lbl.screen_x = static_cast<int>(std::round(scr.x)) + 4;
                lbl.screen_y = static_cast<int>(std::round(scr.y)) - 8;
                lbl.ndc_depth_z = scr.z;
                lbl.text = std::move(txt);
                lbl.color_rgb = resolve_layer_rgb(b.capa_id, 0x0F766E);
                labels.push_back(std::move(lbl));
            }
        }
    }

    // 3. Referencias de Láminas MEF (`L1 (20 cm C25/30)`) y Paños de Carga (`Paño 1`)
    if (refs.mostrar_referencias_laminas_panyos) {
        for (const auto& lam : obra_.estructura().laminas) {
            if (!cad::CadPicker::is_lamina_visible(obra_, lam, cat_filter) || lam.vertices.empty()) continue;
            core::Vec3d centroid{0.0, 0.0, 0.0};
            for (const auto& v : lam.vertices) centroid = centroid + v;
            centroid = centroid * (1.0 / static_cast<double>(lam.vertices.size()));
            const core::Vec3d scr = cam.project_to_screen(centroid, viewport_w, viewport_h);
            if (scr.z < -1.0 || scr.z > 1.0) continue;

            ProjectedViewportLabel2d lbl{};
            lbl.kind = cad::EntityKind::Lamina;
            lbl.entity_id = lam.id;
            lbl.world_pos = centroid;
            lbl.screen_x = static_cast<int>(std::round(scr.x));
            lbl.screen_y = static_cast<int>(std::round(scr.y));
            lbl.ndc_depth_z = scr.z;
            lbl.text = "L" + std::to_string(lam.id) + " (e=" +
                       FormatDoubleCompact(lam.espesor_m * 100.0, 0) + " cm)";
            lbl.color_rgb = resolve_layer_rgb(lam.capa_id, 0x7C3AED);
            labels.push_back(std::move(lbl));
        }

        for (const auto& pan : obra_.estructura().panyos) {
            if (!cad::CadPicker::is_panyo_visible(obra_, pan, cat_filter) || pan.vertices.empty()) continue;
            core::Vec3d centroid{0.0, 0.0, 0.0};
            for (const auto& v : pan.vertices) centroid = centroid + v;
            centroid = centroid * (1.0 / static_cast<double>(pan.vertices.size()));
            const core::Vec3d scr = cam.project_to_screen(centroid, viewport_w, viewport_h);
            if (scr.z < -1.0 || scr.z > 1.0) continue;

            ProjectedViewportLabel2d lbl{};
            lbl.kind = cad::EntityKind::Panyo;
            lbl.entity_id = pan.id;
            lbl.world_pos = centroid;
            lbl.screen_x = static_cast<int>(std::round(scr.x));
            lbl.screen_y = static_cast<int>(std::round(scr.y)) + 12;
            lbl.ndc_depth_z = scr.z;
            lbl.text = pan.referencia.empty() ? ("Paño " + std::to_string(pan.id)) : pan.referencia;
            lbl.color_rgb = resolve_layer_rgb(pan.capa_id, 0x4D7C0F);
            labels.push_back(std::move(lbl));
        }
    }

    // 4. Fase 23 (A-064): Etiquetas numéricas proyectadas de Cargas 3D (`CargaPuntualNudo`, `CargaLinealBarra`, `CargaSuperficialPanyo`, `CargaLamina3d`)
    if (obra_.estructura().config_vis_cargas.mostrar_cargas_visibles &&
        obra_.estructura().config_vis_cargas.mostrar_valores_numericos) {
        const auto loads_3d = build_active_loads_3d_scene();
        for (const auto& ll : loads_3d.labels_3d) {
            const core::Vec3d scr = cam.project_to_screen(ll.world_pos, viewport_w, viewport_h);
            if (scr.z < -1.0 || scr.z > 1.0) continue;
            ProjectedViewportLabel2d lbl{};
            lbl.kind = ll.kind;
            lbl.entity_id = ll.entity_id;
            lbl.world_pos = ll.world_pos;
            lbl.screen_x = static_cast<int>(std::round(scr.x)) + 4;
            lbl.screen_y = static_cast<int>(std::round(scr.y)) - 10;
            lbl.ndc_depth_z = scr.z;
            lbl.text = ll.text;
            lbl.color_rgb = ll.color_rgb;
            labels.push_back(std::move(lbl));
        }
    }

    last_projected_viewport_labels_ = labels;
    return labels;
}

bool AppWindow::open_niveles_plantas_dialog() {
    if (obra_.estructura().niveles.empty()) {
        obra_.add_nivel_planta("Planta 1", 3.0, 3.0, 1);
        mdi_manager_.create_view_planta_nivel(obra_.estructura().niveles.back());
    }
    dlg_niveles_plantas_.load_from_obra(obra_);
    active_modal_ = ActiveModalDialog::NivelesPlantas;
    status_bar_text_ = dlg_niveles_plantas_.resumen_estado();
    return true;
}

bool AppWindow::confirm_niveles_plantas_dialog() {
    if (active_modal_ != ActiveModalDialog::NivelesPlantas) {
        return false;
    }
    push_obra_undo_snapshot("Gestión de Niveles y Plantas");
    const bool ok = dlg_niveles_plantas_.apply_to_obra(obra_, mdi_manager_, true);
    active_modal_ = ActiveModalDialog::None;
    status_bar_text_ = "Niveles y plantas actualizados: " + dlg_niveles_plantas_.resumen_estado();
    return ok;
}

bool AppWindow::open_cuadros_tirantes_rotulas_dialog(std::size_t initial_tab) {
    auto bar_ids = selected_entity_ids(cad::EntityKind::Barra);
    dlg_cuadros_tirantes_rotulas_.load_from_obra(obra_, std::move(bar_ids), initial_tab);
    active_modal_ = ActiveModalDialog::CuadrosTirantesRotulas;
    status_bar_text_ = dlg_cuadros_tirantes_rotulas_.ultimo_mensaje();
    return true;
}

bool AppWindow::confirm_cuadros_tirantes_rotulas_dialog() {
    if (active_modal_ != ActiveModalDialog::CuadrosTirantesRotulas) {
        return false;
    }
    push_obra_undo_snapshot("Cuadros de Tirantes y Rótulas Plásticas");
    const bool ok = dlg_cuadros_tirantes_rotulas_.apply_to_obra(obra_);
    active_modal_ = ActiveModalDialog::None;
    status_bar_text_ = dlg_cuadros_tirantes_rotulas_.ultimo_mensaje();
    return ok;
}

bool AppWindow::open_compositor_planos_obra_dialog() {
    if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
        last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
    }
    if (last_baseplates_.empty() && !obra_.estructura().barras.empty()) {
        last_baseplates_ = connections::ConnectionsEngine::generar_todas_las_placas_anclaje(obra_);
    }
    if (last_connections_.empty() && !obra_.estructura().barras.empty()) {
        last_connections_ = connections::ConnectionsEngine::detectar_y_generar_uniones_obra(obra_, last_solver_summary_);
    }
    if (last_foundation_model_.zapatas.empty() && !obra_.estructura().nudos.empty()) {
        last_foundation_model_ = foundation::FoundationEngine::generate_automatic_foundation(
            obra_, &last_solver_summary_, false, true);
    }
    dlg_compositor_planos_obra_.load_from_obra(
        obra_, &last_baseplates_, &last_connections_, &last_foundation_model_);
    last_exported_payload_ = dlg_compositor_planos_obra_.exportar_dxf();
    active_modal_ = ActiveModalDialog::CompositorPlanosObra;
    status_bar_text_ = dlg_compositor_planos_obra_.ultimo_mensaje();
    return true;
}

bool AppWindow::confirm_compositor_planos_obra_dialog(std::string_view format_ext) {
    if (active_modal_ != ActiveModalDialog::CompositorPlanosObra) {
        return false;
    }
    dlg_compositor_planos_obra_.recomponer_en_vivo(
        obra_, &last_baseplates_, &last_connections_, &last_foundation_model_);
    const std::string fmt_up = core::StringUtils::to_upper(format_ext);
    if (fmt_up.find("PDF") != std::string::npos) {
        last_exported_payload_ = dlg_compositor_planos_obra_.exportar_pdf();
    } else if (fmt_up.find("SVG") != std::string::npos || fmt_up.find("DWG") != std::string::npos) {
        last_exported_payload_ = dlg_compositor_planos_obra_.exportar_svg_dwg();
    } else {
        last_exported_payload_ = dlg_compositor_planos_obra_.exportar_dxf();
    }
    active_modal_ = ActiveModalDialog::None;
    status_bar_text_ = "Plano compuesto y exportado (" + fmt_up + ", " +
                       std::to_string(last_exported_payload_.size()) + " bytes): " +
                       dlg_compositor_planos_obra_.ultimo_mensaje();
    return !last_exported_payload_.empty();
}

// -----------------------------------------------------------------------------
// Fase 19 (A-052, A-053, A-054): Apertura y confirmación de Diálogos Modales de
// Gestión de Vistas 2D/3D MDI, Piezas/Agrupaciones/Grupos de Flecha y
// Configurador de Listados de Obra por Capítulos
// -----------------------------------------------------------------------------

bool AppWindow::open_gestion_vistas_mdi_dialog(ModoCreacionVistaMdi initial_mode) {
    auto bar_ids = selected_entity_ids(cad::EntityKind::Barra);
    dlg_gestion_vistas_mdi_.load_from_mdi(obra_, mdi_manager_, std::move(bar_ids), initial_mode);
    active_modal_ = ActiveModalDialog::GestionVistasMdi;
    status_bar_text_ = dlg_gestion_vistas_mdi_.ultimo_mensaje();
    return true;
}

bool AppWindow::confirm_gestion_vistas_mdi_dialog() {
    if (active_modal_ != ActiveModalDialog::GestionVistasMdi) {
        return false;
    }
    const std::uint32_t new_id = dlg_gestion_vistas_mdi_.crear_nueva_vista(obra_, mdi_manager_);
    active_modal_ = ActiveModalDialog::None;
    status_bar_text_ = dlg_gestion_vistas_mdi_.ultimo_mensaje();
    return new_id != 0;
}

bool AppWindow::open_piezas_agrupaciones_flecha_dialog(std::size_t initial_tab) {
    if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
        last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
    }
    auto bar_ids = selected_entity_ids(cad::EntityKind::Barra);
    dlg_piezas_agrupaciones_flecha_.load_from_obra(obra_, &last_solver_summary_, std::move(bar_ids), initial_tab);
    active_modal_ = ActiveModalDialog::PiezasAgrupacionesFlecha;
    status_bar_text_ = dlg_piezas_agrupaciones_flecha_.ultimo_mensaje();
    return true;
}

bool AppWindow::confirm_piezas_agrupaciones_flecha_dialog() {
    if (active_modal_ != ActiveModalDialog::PiezasAgrupacionesFlecha) {
        return false;
    }
    if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
        last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
    }
    if (!obra_.estructura().grupos_flecha.empty()) {
        dlg_piezas_agrupaciones_flecha_.comprobar_flecha_combinada_grupo(obra_, last_solver_summary_, 0);
    }
    active_modal_ = ActiveModalDialog::None;
    status_bar_text_ = dlg_piezas_agrupaciones_flecha_.ultimo_mensaje();
    return true;
}

bool AppWindow::open_configurador_listados_obra_dialog() {
    if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
        last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
    }
    if (last_design_summary_.comprobaciones_barras.empty() && !obra_.estructura().barras.empty()) {
        last_design_summary_ = codes::MemberDesignEngine::comprobar_todas_las_barras(obra_, last_solver_summary_);
    }
    if (last_baseplates_.empty() && !obra_.estructura().barras.empty()) {
        last_baseplates_ = connections::ConnectionsEngine::generar_todas_las_placas_anclaje(obra_);
    }
    if (last_connections_.empty() && !obra_.estructura().barras.empty()) {
        last_connections_ = connections::ConnectionsEngine::detectar_y_generar_uniones_obra(obra_, last_solver_summary_);
    }
    if (last_foundation_model_.zapatas.empty() && !obra_.estructura().nudos.empty()) {
        last_foundation_model_ = foundation::FoundationEngine::generate_automatic_foundation(
            obra_, &last_solver_summary_, false, true);
    }
    dlg_configurador_listados_obra_.load_from_obra(
        obra_, &last_solver_summary_, &last_design_summary_,
        &last_baseplates_, &last_connections_, &last_foundation_model_);
    last_report_doc_ = dlg_configurador_listados_obra_.documento_actual();
    last_exported_payload_ = dlg_configurador_listados_obra_.exportar_formato_activo();
    active_modal_ = ActiveModalDialog::ConfiguradorListadosObra;
    status_bar_text_ = dlg_configurador_listados_obra_.ultimo_mensaje();
    return true;
}

bool AppWindow::confirm_configurador_listados_obra_dialog(io::FormatoExportacionListado formato) {
    if (active_modal_ != ActiveModalDialog::ConfiguradorListadosObra) {
        return false;
    }
    dlg_configurador_listados_obra_.set_formato_activo(formato);
    last_report_doc_ = dlg_configurador_listados_obra_.regenerar_previsualizacion(
        obra_, &last_solver_summary_, &last_design_summary_,
        &last_baseplates_, &last_connections_, &last_foundation_model_);
    last_exported_payload_ = dlg_configurador_listados_obra_.exportar_en_formato(formato);
    active_modal_ = ActiveModalDialog::None;
    status_bar_text_ = "Listado de Obra exportado en formato " +
                       std::string(DialogoConfiguradorListadosObra::nombre_formato(formato)) +
                       " (" + std::to_string(last_report_doc_.capitulos.size()) + " capítulos, " +
                       std::to_string(last_exported_payload_.size()) + " bytes).";
    return !last_exported_payload_.empty();
}

// -----------------------------------------------------------------------------
// Fase 20 (A-055, A-056, A-057): Apertura y confirmación de Diafragmas Rígidos
// y Ligaduras de Nudos, Comprobación Normativa Detallada por Barra y BIMserver.center
// -----------------------------------------------------------------------------

bool AppWindow::open_diafragmas_y_ligaduras_dialog(std::size_t initial_tab) {
    std::vector<std::uint32_t> sel_nudos = selected_entity_ids(cad::EntityKind::Nudo);
    dlg_diafragmas_y_ligaduras_.load_from_obra(obra_, sel_nudos, initial_tab);
    active_modal_ = ActiveModalDialog::DiafragmasYLigaduras;
    status_bar_text_ = dlg_diafragmas_y_ligaduras_.ultimo_mensaje();
    return true;
}

bool AppWindow::confirm_diafragmas_y_ligaduras_dialog() {
    if (active_modal_ != ActiveModalDialog::DiafragmasYLigaduras) {
        return false;
    }
    active_modal_ = ActiveModalDialog::None;
    status_bar_text_ = dlg_diafragmas_y_ligaduras_.ultimo_mensaje();
    return true;
}

bool AppWindow::open_comprobacion_barra_detallada_dialog(std::uint32_t barra_id) {
    if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
        last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
    }
    if (barra_id == 0) {
        const auto sel_bars = selected_entity_ids(cad::EntityKind::Barra);
        if (!sel_bars.empty()) {
            barra_id = sel_bars.front();
        }
    }
    dlg_comprobacion_barra_detallada_.load_for_barra(obra_, last_solver_summary_, barra_id);
    last_design_summary_ = codes::MemberDesignEngine::comprobar_todas_las_barras(obra_, last_solver_summary_);
    last_utilization_colors_ = cad::ResultsVisualizationEngine::generar_mapa_colores_aprovechamiento_barras(
        obra_, last_design_summary_);
    last_exported_payload_ = dlg_comprobacion_barra_detallada_.listado_justificado_texto();
    active_modal_ = ActiveModalDialog::ComprobacionBarraDetallada;
    status_bar_text_ = dlg_comprobacion_barra_detallada_.ultimo_mensaje();
    return true;
}

bool AppWindow::confirm_comprobacion_barra_detallada_dialog() {
    if (active_modal_ != ActiveModalDialog::ComprobacionBarraDetallada) {
        return false;
    }
    if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
        last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
    }
    last_design_summary_ = codes::MemberDesignEngine::comprobar_todas_las_barras(obra_, last_solver_summary_);
    last_utilization_colors_ = cad::ResultsVisualizationEngine::generar_mapa_colores_aprovechamiento_barras(
        obra_, last_design_summary_);
    last_exported_payload_ = dlg_comprobacion_barra_detallada_.listado_justificado_texto();
    active_modal_ = ActiveModalDialog::None;
    status_bar_text_ = dlg_comprobacion_barra_detallada_.ultimo_mensaje();
    return true;
}

bool AppWindow::open_bim_server_center_dialog(std::string_view comando_inicial) {
    if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
        last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
    }
    if (last_design_summary_.comprobaciones_barras.empty() && !obra_.estructura().barras.empty()) {
        last_design_summary_ = codes::MemberDesignEngine::comprobar_todas_las_barras(obra_, last_solver_summary_);
    }
    dlg_bim_server_center_.load_from_obra(obra_, comando_inicial);
    if (comando_inicial == "exportar_bim") {
        dlg_bim_server_center_.exportar_y_compartir_paquete_openbim(
            obra_, &last_solver_summary_, &last_design_summary_,
            &last_baseplates_, &last_connections_, &last_foundation_model_, false);
    }
    if (!dlg_bim_server_center_.ultimo_paquete_exportado().payload_ifc.empty()) {
        last_exported_payload_ = dlg_bim_server_center_.ultimo_paquete_exportado().payload_ifc;
    }
    active_modal_ = ActiveModalDialog::BimServerCenter;
    status_bar_text_ = dlg_bim_server_center_.ultimo_mensaje();
    return true;
}

bool AppWindow::confirm_bim_server_center_dialog(bool escribir_en_disco) {
    if (active_modal_ != ActiveModalDialog::BimServerCenter) {
        return false;
    }
    const auto pkg = dlg_bim_server_center_.exportar_y_compartir_paquete_openbim(
        obra_, &last_solver_summary_, &last_design_summary_,
        &last_baseplates_, &last_connections_, &last_foundation_model_,
        escribir_en_disco);
    last_exported_payload_ = pkg.payload_ifc;
    active_modal_ = ActiveModalDialog::None;
    status_bar_text_ = dlg_bim_server_center_.ultimo_mensaje();
    return pkg.exito;
}

// -----------------------------------------------------------------------------
// Fase 21 (A-058, A-059, A-060): Apertura y confirmación de Diálogos Modales de
// Hipótesis Adicionales y Combinaciones, Plantillas DXF/DWG y Escalas de Cargas,
// y Análisis de Estabilidad Global/Pandeo y Sismo Dinámico Modal Espectral
// -----------------------------------------------------------------------------

bool AppWindow::open_hipotesis_y_combinaciones_dialog(std::size_t initial_tab) {
    dlg_hipotesis_y_combinaciones_.load_from_obra(obra_, initial_tab);
    active_modal_ = ActiveModalDialog::HipotesisYCombinaciones;
    status_bar_text_ = dlg_hipotesis_y_combinaciones_.ultimo_mensaje();
    return true;
}

bool AppWindow::confirm_hipotesis_y_combinaciones_dialog() {
    if (active_modal_ != ActiveModalDialog::HipotesisYCombinaciones) {
        return false;
    }
    push_obra_undo_snapshot("Gestión de Hipótesis y Combinaciones ELU/ELS");
    const bool ok = dlg_hipotesis_y_combinaciones_.apply_to_obra(obra_);
    active_modal_ = ActiveModalDialog::None;
    status_bar_text_ = dlg_hipotesis_y_combinaciones_.ultimo_mensaje();
    return ok;
}

bool AppWindow::open_plantillas_dxf_y_escalas_cargas_dialog(std::size_t initial_tab) {
    dlg_plantillas_dxf_y_escalas_cargas_.load_from_obra_and_cad(
        obra_, dxf_template_, snap_engine_.config(), initial_tab);
    dlg_plantillas_dxf_y_escalas_cargas_.reconstruir_dxf_template_compuesto(dxf_template_);
    active_modal_ = ActiveModalDialog::PlantillasDxfYEscalasCargas;
    status_bar_text_ = dlg_plantillas_dxf_y_escalas_cargas_.ultimo_mensaje();
    return true;
}

bool AppWindow::confirm_plantillas_dxf_y_escalas_cargas_dialog() {
    if (active_modal_ != ActiveModalDialog::PlantillasDxfYEscalasCargas) {
        return false;
    }
    push_obra_undo_snapshot("Plantillas DXF y Escalas de Cargas");
    const bool ok = dlg_plantillas_dxf_y_escalas_cargas_.apply_to_obra_and_cad(
        obra_, dxf_template_, snap_engine_.config());
    docking_.cad_captures_mut(obra_.solapa_activa()).plantilla_dxf =
        snap_engine_.config().snap_plantilla_dxf;
    active_modal_ = ActiveModalDialog::None;
    status_bar_text_ = dlg_plantillas_dxf_y_escalas_cargas_.ultimo_mensaje();
    return ok;
}

bool AppWindow::open_analisis_modal_y_pandeo_global_dialog(std::size_t initial_tab) {
    if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
        last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
    }
    dlg_analisis_modal_y_pandeo_global_.load_and_calculate(obra_, last_solver_summary_, initial_tab);
    if (initial_tab == 0) {
        dlg_analisis_modal_y_pandeo_global_.activar_deformada_modo_vibracion_en_visor_3d(
            obra_, last_solver_summary_, last_deformed_scene_, 1);
    } else {
        dlg_analisis_modal_y_pandeo_global_.activar_deformada_modo_pandeo_en_visor_3d(
            obra_, last_solver_summary_, last_deformed_scene_, 1);
    }
    base_deformed_scene_for_anim_ = last_deformed_scene_;
    active_modal_ = ActiveModalDialog::AnalisisModalYPandeoGlobal;
    status_bar_text_ = dlg_analisis_modal_y_pandeo_global_.ultimo_mensaje();
    return true;
}

bool AppWindow::confirm_analisis_modal_y_pandeo_global_dialog() {
    if (active_modal_ != ActiveModalDialog::AnalisisModalYPandeoGlobal) {
        return false;
    }
    if (dlg_analisis_modal_y_pandeo_global_.active_tab_index() == 0) {
        dlg_analisis_modal_y_pandeo_global_.activar_deformada_modo_vibracion_en_visor_3d(
            obra_, last_solver_summary_, last_deformed_scene_);
    } else {
        dlg_analisis_modal_y_pandeo_global_.activar_deformada_modo_pandeo_en_visor_3d(
            obra_, last_solver_summary_, last_deformed_scene_);
    }
    base_deformed_scene_for_anim_ = last_deformed_scene_;
    active_modal_ = ActiveModalDialog::None;
    status_bar_text_ = dlg_analisis_modal_y_pandeo_global_.ultimo_mensaje();
    return true;
}

// -----------------------------------------------------------------------------
// Fase 22 (A-061, A-062, A-063): Apertura y confirmación de Diálogos Modales de
// Análisis No Lineal/Pandeo por Barras, Visor Global de Incidencias/Empresillado
// y Opciones de Uniones + Editor Avanzado de Encepados/Pilotes/Micropilotes
// -----------------------------------------------------------------------------

bool AppWindow::open_analisis_no_lineal_y_pandeo_barras_dialog(std::size_t initial_tab) {
    if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
        last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
    }
    const auto sel_bars = selected_entity_ids(cad::EntityKind::Barra);
    dlg_analisis_no_lineal_y_pandeo_barras_.load_from_obra(
        obra_, last_solver_summary_, initial_tab, sel_bars);
    active_modal_ = ActiveModalDialog::AnalisisNoLinealYPandeoBarras;
    status_bar_text_ = dlg_analisis_no_lineal_y_pandeo_barras_.ultimo_mensaje();
    return true;
}

bool AppWindow::confirm_analisis_no_lineal_y_pandeo_barras_dialog() {
    if (active_modal_ != ActiveModalDialog::AnalisisNoLinealYPandeoBarras) {
        return false;
    }
    push_obra_undo_snapshot("Análisis No Lineal y Coeficientes de Pandeo por Barras");
    const auto sel_bars = selected_entity_ids(cad::EntityKind::Barra);
    if (!sel_bars.empty()) {
        dlg_analisis_no_lineal_y_pandeo_barras_.set_barras_seleccionadas_ids(sel_bars);
    }
    if (dlg_analisis_no_lineal_y_pandeo_barras_.active_tab_index() == 0) {
        dlg_analisis_no_lineal_y_pandeo_barras_.ejecutar_calculo_no_lineal_en_vivo(
            obra_, last_solver_summary_);
    } else if (dlg_analisis_no_lineal_y_pandeo_barras_.active_tab_index() == 1) {
        dlg_analisis_no_lineal_y_pandeo_barras_.ejecutar_pandeo_grupo_seleccionado(
            obra_, last_solver_summary_);
    } else {
        dlg_analisis_no_lineal_y_pandeo_barras_.aplicar_coeficientes_beta_a_obra(obra_, false);
        if (!obra_.estructura().barras.empty()) {
            last_design_summary_ = codes::MemberDesignEngine::comprobar_todas_las_barras(
                obra_, last_solver_summary_);
            last_utilization_colors_ = cad::ResultsVisualizationEngine::generar_mapa_colores_aprovechamiento_barras(
                obra_, last_design_summary_);
        }
    }
    active_modal_ = ActiveModalDialog::None;
    status_bar_text_ = dlg_analisis_no_lineal_y_pandeo_barras_.ultimo_mensaje();
    return true;
}

bool AppWindow::open_visor_incidencias_y_empresillado_dialog(
    std::size_t initial_tab,
    SubsistemaIncidenciaCalculo initial_filter,
    std::uint32_t barra_id) {
    if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
        last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
    }
    if (last_design_summary_.comprobaciones_barras.empty() && !obra_.estructura().barras.empty()) {
        last_design_summary_ = codes::MemberDesignEngine::comprobar_todas_las_barras(
            obra_, last_solver_summary_);
        last_utilization_colors_ = cad::ResultsVisualizationEngine::generar_mapa_colores_aprovechamiento_barras(
            obra_, last_design_summary_);
    }
    dlg_visor_incidencias_y_empresillado_.load_and_evaluate(
        obra_,
        last_solver_summary_,
        last_design_summary_,
        last_baseplates_,
        last_connections_,
        last_foundation_model_,
        initial_tab,
        initial_filter,
        barra_id);
    active_modal_ = ActiveModalDialog::VisorIncidenciasYEmpresillado;
    status_bar_text_ = dlg_visor_incidencias_y_empresillado_.ultimo_mensaje();
    return true;
}

bool AppWindow::confirm_visor_incidencias_y_empresillado_dialog() {
    if (active_modal_ != ActiveModalDialog::VisorIncidenciasYEmpresillado) {
        return false;
    }
    if (dlg_visor_incidencias_y_empresillado_.active_tab_index() == 1) {
        push_obra_undo_snapshot("Dimensionamiento de Empresillado de Barra Compuesta");
        dlg_visor_incidencias_y_empresillado_.aplicar_empresillado_a_obra(obra_);
    } else {
        last_exported_payload_ = dlg_visor_incidencias_y_empresillado_.generar_informe_texto_incidencias(obra_);
    }
    active_modal_ = ActiveModalDialog::None;
    status_bar_text_ = dlg_visor_incidencias_y_empresillado_.ultimo_mensaje();
    return true;
}

bool AppWindow::focus_selected_incident_in_3d() {
    const auto inc = dlg_visor_incidencias_y_empresillado_.incidencia_seleccionada();
    if (!inc.has_value()) {
        return false;
    }
    const bool ok = dlg_visor_incidencias_y_empresillado_.enfocar_incidencia_en_visor_3d(
        selected_entities_, mdi_manager_);
    if (ok) {
        status_bar_text_ = "Elemento enfocado en visor 3D: " + inc->referencia_elemento +
                           " (" + inc->descripcion_detallada + ")";
    }
    return ok;
}

bool AppWindow::jump_to_selected_incident_check_dialog() {
    const auto inc = dlg_visor_incidencias_y_empresillado_.incidencia_seleccionada();
    if (!inc.has_value()) {
        return false;
    }
    focus_selected_incident_in_3d();
    switch (inc->subsistema) {
        case SubsistemaIncidenciaCalculo::BarrasEluElsFuego:
            return open_comprobacion_barra_detallada_dialog(inc->elemento_id);
        case SubsistemaIncidenciaCalculo::PilaresYVigasHormigon:
            if (inc->referencia_elemento.find("Pórtico") != std::string::npos ||
                inc->referencia_elemento.find("Viga") != std::string::npos) {
                return open_editor_viga_hormigon_dialog(inc->elemento_id, 0);
            }
            return open_editor_pilar_hormigon_dialog(inc->elemento_id, 0);
        case SubsistemaIncidenciaCalculo::UnionesYPlacasAnclaje:
            if (inc->referencia_elemento.find("Placa") != std::string::npos) {
                return open_edicion_placa_anclaje_dialog(inc->elemento_id);
            }
            return open_editor_union_metalica_dialog(inc->elemento_id);
        case SubsistemaIncidenciaCalculo::Cimentacion:
            if (inc->referencia_elemento.find("Encepado") != std::string::npos) {
                return open_opciones_uniones_y_encepados_pilotes_dialog(1, inc->elemento_id);
            }
            return open_edicion_cimentacion_dialog(ModoElementoCimentacionModal::Zapata, inc->elemento_id);
        case SubsistemaIncidenciaCalculo::Todos:
            break;
    }
    return open_comprobacion_barra_detallada_dialog(inc->elemento_id);
}

std::size_t AppWindow::redimensionar_incidencias_con_fallo() {
    push_obra_undo_snapshot("Redimensionamiento Óptimo de Elementos con Fallo");
    const std::size_t n_mod = dlg_visor_incidencias_y_empresillado_.redimensionar_elementos_con_fallo(
        obra_,
        last_solver_summary_,
        last_design_summary_,
        last_baseplates_,
        last_connections_,
        last_foundation_model_);
    last_utilization_colors_ = cad::ResultsVisualizationEngine::generar_mapa_colores_aprovechamiento_barras(
        obra_, last_design_summary_);
    last_exported_payload_ = dlg_visor_incidencias_y_empresillado_.generar_informe_texto_incidencias(obra_);
    status_bar_text_ = dlg_visor_incidencias_y_empresillado_.ultimo_mensaje();
    return n_mod;
}

bool AppWindow::open_opciones_uniones_y_encepados_pilotes_dialog(
    std::size_t initial_tab,
    std::uint32_t target_encepado_id) {
    if (last_solver_summary_.resultados_hipotesis.empty() && !obra_.estructura().barras.empty()) {
        last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
    }
    dlg_opciones_uniones_y_encepados_pilotes_.load_from_models(
        obra_, last_solver_summary_, last_connections_, last_foundation_model_,
        initial_tab, target_encepado_id);
    active_modal_ = ActiveModalDialog::OpcionesUnionesYEncepadosPilotes;
    status_bar_text_ = dlg_opciones_uniones_y_encepados_pilotes_.ultimo_mensaje();
    return true;
}

bool AppWindow::confirm_opciones_uniones_y_encepados_pilotes_dialog() {
    if (active_modal_ != ActiveModalDialog::OpcionesUnionesYEncepadosPilotes) {
        return false;
    }
    push_obra_undo_snapshot("Opciones de Uniones y Editor Avanzado de Encepados/Pilotes");
    const bool ok = dlg_opciones_uniones_y_encepados_pilotes_.apply_to_models(
        obra_, last_solver_summary_, last_connections_, last_foundation_model_);
    active_modal_ = ActiveModalDialog::None;
    status_bar_text_ = dlg_opciones_uniones_y_encepados_pilotes_.ultimo_mensaje();
    return ok;
}

bool AppWindow::open_generador_viento_3d_y_orografia_dialog(std::size_t initial_tab) {
    dlg_generador_viento_3d_.load_from_obra(obra_, initial_tab);
    active_modal_ = ActiveModalDialog::GeneradorViento3dYOrografia;
    status_bar_text_ = dlg_generador_viento_3d_.ultimo_mensaje();
    return true;
}

bool AppWindow::confirm_generador_viento_3d_y_orografia_dialog() {
    if (active_modal_ != ActiveModalDialog::GeneradorViento3dYOrografia) {
        return false;
    }
    push_obra_undo_snapshot("Generación Global de Cargas de Viento 3D y Orografía");
    const bool ok = dlg_generador_viento_3d_.apply_to_obra(obra_);
    last_exported_payload_ = dlg_generador_viento_3d_.generar_listado_justificativo(obra_);
    active_modal_ = ActiveModalDialog::None;
    status_bar_text_ = dlg_generador_viento_3d_.ultimo_mensaje();
    return ok;
}

std::string AppWindow::window_title() const {
    if (!obra_.abierta()) {
        return "CYPE 3D v2027.a (CypeClon C++20)";
    }
    return "CYPE 3D v2027.a (CypeClon C++20) - " + obra_.datos_generales().clave + ".ed3";
}

void AppWindow::load_default_demo_project() {
    obra_ = model::Obra{};
    obra_.set_abierta(true);
    obra_.datos_generales_mut().clave = "NaveIndustrial2027";
    obra_.datos_generales_mut().descripcion = "Nave Industrial de 2 Vanos con Puente Grúa, Uniones y Cimentación";
    obra_.datos_generales_mut().con_sismo_dinamico = true;
    obra_.datos_generales_mut().modos_vibracion_sismo = 6;

    // Generar 3 pórticos a dos aguas (Y = 0, 6, 12 m), luz X = 16 m, altura alero Z = 6 m, cumbrera Z = 8 m
    std::array<std::uint32_t, 3> n_base_izq{};
    std::array<std::uint32_t, 3> n_base_der{};
    std::array<std::uint32_t, 3> n_alero_izq{};
    std::array<std::uint32_t, 3> n_alero_der{};
    std::array<std::uint32_t, 3> n_cumb{};

    for (std::size_t idx = 0; idx < 3; ++idx) {
        const double y = static_cast<double>(idx) * 6.0;
        n_base_izq[idx]  = obra_.add_nudo({0.0,  y, 0.0}, model::VinculacionExterior::Empotrado);
        n_base_der[idx]  = obra_.add_nudo({16.0, y, 0.0}, model::VinculacionExterior::Empotrado);
        n_alero_izq[idx] = obra_.add_nudo({0.0,  y, 6.0}, model::VinculacionExterior::Libre);
        n_alero_der[idx] = obra_.add_nudo({16.0, y, 6.0}, model::VinculacionExterior::Libre);
        n_cumb[idx]      = obra_.add_nudo({8.0,  y, 8.0}, model::VinculacionExterior::Libre);

        // Pilares HEB 240 y dinteles IPE 300
        const auto b_pil_i = obra_.add_barra(n_base_izq[idx], n_alero_izq[idx], "HEB 240", "S275");
        const auto b_pil_d = obra_.add_barra(n_base_der[idx], n_alero_der[idx], "HEB 240", "S275");
        const auto b_din_i = obra_.add_barra(n_alero_izq[idx], n_cumb[idx],     "IPE 300", "S275");
        const auto b_din_d = obra_.add_barra(n_cumb[idx],      n_alero_der[idx],"IPE 300", "S275");

        if (auto* bp = obra_.find_barra_mut(b_pil_i)) bp->tipo_estructural = model::TipoBarraEstructural::ColumnaPilar;
        if (auto* bp = obra_.find_barra_mut(b_pil_d)) bp->tipo_estructural = model::TipoBarraEstructural::ColumnaPilar;
        if (auto* bd = obra_.find_barra_mut(b_din_i)) bd->tipo_estructural = model::TipoBarraEstructural::Viga;
        if (auto* bd = obra_.find_barra_mut(b_din_d)) bd->tipo_estructural = model::TipoBarraEstructural::Viga;

        // Cargas en nudos y cargas uniformes sobre dinteles
        obra_.add_carga_puntual_nudo(n_alero_izq[idx], 1, {18.0, 0.0, -45.0});
        obra_.add_carga_puntual_nudo(n_cumb[idx],      1, {0.0,  0.0, -65.0});
        obra_.add_carga_lineal_barra(b_din_i, 1, 8.5, 8.5, {0.0, 0.0, -1.0});
        obra_.add_carga_lineal_barra(b_din_d, 1, 8.5, 8.5, {0.0, 0.0, -1.0});
    }

    // Vigas de atado en aleros y correas ZF 200x2.5 en cumbrera + cruces de San Andrés (Tirantes R 16)
    for (std::size_t idx = 0; idx < 2; ++idx) {
        const auto b_at_i = obra_.add_barra(n_alero_izq[idx], n_alero_izq[idx + 1], "IPE 200", "S275");
        const auto b_at_d = obra_.add_barra(n_alero_der[idx], n_alero_der[idx + 1], "IPE 200", "S275");
        const auto b_cor  = obra_.add_barra(n_cumb[idx],      n_cumb[idx + 1],      "ZF 200x2.5", "S235");
        if (auto* b = obra_.find_barra_mut(b_at_i)) b->tipo_estructural = model::TipoBarraEstructural::Viga;
        if (auto* b = obra_.find_barra_mut(b_at_d)) b->tipo_estructural = model::TipoBarraEstructural::Viga;
        if (auto* b = obra_.find_barra_mut(b_cor))  b->tipo_estructural = model::TipoBarraEstructural::Viga;

        const auto t1 = obra_.add_barra(n_alero_izq[idx],     n_cumb[idx + 1], "R 16", "S275");
        const auto t2 = obra_.add_barra(n_alero_izq[idx + 1], n_cumb[idx],     "R 16", "S275");
        if (auto* t = obra_.find_barra_mut(t1)) {
            t->tipo_estructural = model::TipoBarraEstructural::Tirante;
            t->es_tirante = true;
        }
        if (auto* t = obra_.find_barra_mut(t2)) {
            t->tipo_estructural = model::TipoBarraEstructural::Tirante;
            t->es_tirante = true;
        }
    }

    // Losa de cimentación / solera MEF (Lamina3d) y Paños de cubierta (Panyo3d)
    obra_.add_lamina({{0.0, 0.0, 0.0}, {16.0, 0.0, 0.0}, {16.0, 12.0, 0.0}, {0.0, 12.0, 0.0}}, 0.20, "HA-25");
    const auto p_izq = obra_.add_panyo({{0.0, 0.0, 6.0}, {8.0, 0.0, 8.0}, {8.0, 12.0, 8.0}, {0.0, 12.0, 6.0}}, {1.0, 0.0, 0.25}, 1);
    const auto p_der = obra_.add_panyo({{8.0, 0.0, 8.0}, {16.0, 0.0, 6.0}, {16.0, 12.0, 6.0}, {8.0, 12.0, 8.0}}, {1.0, 0.0, -0.25}, 1);
    obra_.add_carga_superficial_panyo(p_izq, 1, 1.20);
    obra_.add_carga_superficial_panyo(p_der, 1, 1.20);

    // Ejecutar cálculo estructural inicial, comprobación ELU/ELS, uniones, placas y cimentación
    last_solver_summary_ = solver::SolverEngine::analyze_linear_static(obra_);
    last_design_summary_ = codes::MemberDesignEngine::comprobar_todas_las_barras(obra_, last_solver_summary_);
    last_utilization_colors_ = cad::ResultsVisualizationEngine::generar_mapa_colores_aprovechamiento_barras(
        obra_, last_design_summary_);
    last_deformed_scene_ = cad::ResultsVisualizationEngine::generar_deformada_3d(
        obra_, last_solver_summary_, cad::ModoOrigenDeformada::HipotesisSimple, 1);
    last_bar_diagrams_ = cad::ResultsVisualizationEngine::generar_diagramas_esfuerzos_barras(
        obra_, last_solver_summary_, cad::ComponenteEsfuerzoBarra::Flector_My, true);
    last_support_reactions_ = cad::ResultsVisualizationEngine::generar_vectores_reacciones_apoyos(
        obra_, last_solver_summary_, 1, false);
    last_baseplates_ = connections::ConnectionsEngine::generar_todas_las_placas_anclaje(obra_);
    for (auto& bp : last_baseplates_) {
        connections::ConnectionsEngine::dimensionar_placa_anclaje(obra_, bp, last_solver_summary_);
    }
    last_connections_ = connections::ConnectionsEngine::detectar_y_generar_uniones_obra(obra_, last_solver_summary_);
    last_foundation_model_ = foundation::FoundationEngine::generate_automatic_foundation(
        obra_, &last_solver_summary_, false, true);
    obra_.cimentacion_mut().elementos.clear();
    for (const auto& zp : last_foundation_model_.zapatas) {
        if (!zp.nudos_arranque_ids.empty()) {
            obra_.add_elemento_cimentacion(
                model::TipoElementoCimentacion::ZapataHormigonArmado,
                zp.nudos_arranque_ids.front(),
                zp.ancho_x_m, zp.ancho_y_m, zp.canto_total_m);
        }
    }
    last_report_doc_ = io::ReportsDrawingsBimEngine::generate_project_report(
        obra_, &last_solver_summary_, &last_design_summary_,
        &last_baseplates_, &last_connections_, &last_foundation_model_);

    if (auto* av = mdi_manager_.active_view_mut()) {
        av->camera.set_preset_view("Isometric");
        av->camera.zoom_extents(obra_.bounding_box(), av->rect.width, av->rect.height);
    }
    welcome_.add_recent_file("D:\\Proyectos\\NaveIndustrial2027.ed3", obra_.datos_generales().descripcion);
    sync_status_bar();
    status_bar_text_ = "Obra cargada y calculada: NaveIndustrial2027.ed3 | Arrastre con el ratón en la vista 3D para orbitar, rueda para zoom y clic en botones del Ribbon.";
}

int AppWindow::run_headless_self_check() const {
    std::cout << "[CypeClon] Ventana principal: " << window_title() << "\n";
    std::cout << "[CypeClon] Sistema de unidades activo: "
              << units::UnitManager::system_name(obra_.datos_generales().sistema_unidades) << "\n";
    std::cout << "[CypeClon] Solapa Estructura (METAL3D_ESTRUCTURA): "
              << ribbon_.estructura_tabs().size() << " pestanas Ribbon registradas.\n";
    std::cout << "[CypeClon] Solapa Cimentacion (ID_CIMENTACION): "
              << ribbon_.cimentacion_groups().size() << " grupos de banda registrados.\n";
    std::cout << "[CypeClon] Total comandos registrados en entomenu/ribbon: "
              << ribbon_.total_registered_commands() << " comandos, "
              << palette_.cached_icon_count() << " iconos en cache componen.dll.\n";
    return 0;
}

#ifdef _WIN32
#include <iomanip>
#include <sstream>
namespace {

enum class GuiEditField {
    None,
    NuevaObraDirectorio,
    NuevaObraClave,
    NuevaObraDescripcion,
    DatosGenDescrObra,
    TerrenoPersistenteMpa,
    TerrenoAccidentalMpa,
    PiloteRozamientoFusteKpa,
    PiloteFraccionDiametro,
    PiloteLongNoColabSupM,
    MicropiloteAdherenciaKpa,
    MicropiloteLongNoColabM,
    HormigonRecubrimientoCm,
    HormigonMermaPct,
    SismoAceleracionG,
    SismoFactorSueloS,
    SismoAmortiguamientoPct,
    SismoFactorQ,
    FuegoTempCriticaC,
    CadCotaTrabajoZ,
    CadQuickCoordExpr,
    CadModalCoordX,
    CadModalCoordY,
    CadModalCoordZ,
    // Fase 14 (A-036 / P-15.2 / T-021): Campos numéricos de diálogos modales de Nudos y Barras
    NudoVincExtKx,
    NudoVincExtKy,
    NudoVincExtKz,
    NudoVincExtKtx,
    NudoVincExtKty,
    NudoVincExtKtz,
    NudoVincExtVecX,
    NudoVincExtVecY,
    NudoVincExtVecZ,
    NudoVincExtDespX,
    NudoVincExtDespY,
    NudoVincExtDespZ,
    NudoVincIntAlpha,
    NudoVincIntRadio,
    BarraDescSepPerfilesMm,
    BarraDescSepPresillasM,
    BarraDescCartelaLongIniM,
    BarraDescCartelaCantoIniMm,
    BarraDescCartelaLongFinM,
    BarraDescCartelaCantoFinMm,
    BarraDispAnguloDeg,
    BarraDispDespYIniM,
    BarraDispDespZIniM,
    BarraDispDespYFinM,
    BarraDispDespZFinM,
    BarraPandeoBetaXY,
    BarraPandeoBetaXZ,
    BarraPandeoLkXY,
    BarraPandeoLkXZ,
    BarraPandeoBetaTorsion,
    BarraPanLatBetaSup,
    BarraPanLatBetaInf,
    BarraPanLatLcSup,
    BarraPanLatLcInf,
    BarraPanLatC1,
    BarraFlechaInstLN,
    BarraFlechaInstAbsMm,
    BarraFlechaActivaLN,
    BarraFlechaActivaAbsMm,
    BarraFlechaTotalLN,
    BarraFlechaTotalAbsMm,
    BarraEmpXYIni,
    BarraEmpXYFin,
    BarraEmpXZIni,
    BarraEmpXZFin,
    BarraEmpTorsionIni,
    BarraEmpTorsionFin,
    BarraKrotXYIni,
    BarraKrotXZIni,
    BarraKrotXYFin,
    BarraKrotXZFin,
    // Fase 14 (A-037 / P-15.3 / T-022): Campos numéricos de diálogos modales de Cargas
    CargaNudoFx,
    CargaNudoFy,
    CargaNudoFz,
    CargaNudoMx,
    CargaNudoMy,
    CargaNudoMz,
    CargaNudoDespX,
    CargaNudoDespY,
    CargaNudoDespZ,
    CargaNudoGiroX,
    CargaNudoGiroY,
    CargaNudoGiroZ,
    CargaBarraQIni,
    CargaBarraQFin,
    CargaBarraXIni,
    CargaBarraXFin,
    CargaBarraDirX,
    CargaBarraDirY,
    CargaBarraDirZ,
    CargaBarraDTUnif,
    CargaBarraDTGrad,
    CargaBarraPretNp,
    CargaBarraPretEp,
    CargaPanyoValorQ,
    CargaPanyoValorQ2,
    CargaPanyoValorQ3,
    CargaPanyoDirX,
    CargaPanyoDirY,
    CargaPanyoDirZ,
    CargaLaminaValorQ,
    CargaLaminaDirX,
    CargaLaminaDirY,
    CargaLaminaDirZ,
    CargaLaminaDTUnif,
    CargaLaminaDTGrad,
    // Fase 14 (A-038 / P-15.4 / T-023): Campos del Generador de Pórticos e Importación DXF/TXT/IFC
    WizardImportPath,
    WizardImportPerfil,
    WizardImportMaterial,
    GenPortNumPorticos,
    GenPortSeparacionM,
    GenPortVanoLuzM,
    GenPortVanoH1M,
    GenPortVanoH2M,
    GenPortVanoHcM,
    GenPortPesoCubierta,
    GenPortPesoFachada,
    GenPortSobrecargaCubierta,
    GenPortSeparacionCorreasM,
    GenPortAltitudNieveM,
    GenPortCoefExposicionNieveCe,
    // Fase 14 (A-039 / P-15.5 / T-024): Campos de Consulta 3D, Cimentación, Placa de Anclaje y Exportación
    Res3dEscalaDeformada,
    Res3dEscalaDiagramas,
    CimAnchoXM,
    CimLargoYM,
    CimCantoHM,
    CimTensionAdmKpa,
    CimNumBarrasX,
    CimDiametroXMm,
    CimNumBarrasY,
    CimDiametroYMm,
    PlacaAnchoXMm,
    PlacaLargoYMm,
    PlacaEspesorMm,
    PlacaNumPernos,
    PlacaDiamPernoMm,
    PlacaLongPernoMm,
    PlacaSoldAlasMm,
    PlacaSoldAlmaMm,
    ExportRutaFichero,
    ExportEscalaPlano,
    // Fase 15 (A-040 / A-041): Campos numéricos de Editores de Pilares H.A., Vigas H.A., Uniones Metálicas y Gestión `.ed3`
    PilarAnchoXM,
    PilarAnchoYM,
    PilarNumEsquinas,
    PilarDiamEsquinaMm,
    PilarNumCaraX,
    PilarDiamCaraXMm,
    PilarNumCaraY,
    PilarDiamCaraYMm,
    PilarDiamEstriboMm,
    PilarSepCentralCm,
    PilarSepCriticaCm,
    VigaAnchoBM,
    VigaCantoHM,
    VigaNumMontajeSup,
    VigaDiamMontajeSupMm,
    VigaNumMontajeInf,
    VigaDiamMontajeInfMm,
    VigaNumRefSupIzq,
    VigaDiamRefSupIzqMm,
    VigaNumRefSupDer,
    VigaDiamRefSupDerMm,
    VigaNumRefInfVano,
    VigaDiamRefInfVanoMm,
    VigaNumPielCara,
    VigaDiamPielMm,
    VigaDiamEstriboMm,
    VigaSepExtremosCm,
    VigaSepCentralCm,
    UnionChapaAnchoMm,
    UnionChapaAltoMm,
    UnionChapaEspesorMm,
    UnionFilasTornillos,
    UnionColsTornillos,
    UnionGargantaSoldMm,
    Ed3RutaFichero,
    Ed3DescripcionObra,
    // Fase 16 (A-043, A-044, A-045): Campos numéricos de Rejilla 3D, Pushover N2, Fuego y Opciones de Cimentación
    RejillaPasoXM,
    RejillaPasoYM,
    RejillaNumLineasX,
    RejillaNumLineasY,
    PushoverNudoCtrlId,
    PushoverNumPasos,
    PushoverDespMaxM,
    FuegoEspesorRevMm,
    FuegoTempCriticaBarraC,
    OpcCimRecInfMm,
    OpcCimRecLatMm,
    OpcCimLimpiezaM,
    OpcCimMermaPct,
    // Fase 17 (A-047 / A-048): Campos numéricos y de texto de Láminas MEF, Biblioteca de Perfiles y Gestión de Capas
    LaminaMefEspesorMm,
    LaminaMefModuloEMpa,
    LaminaMefPoissonNu,
    LaminaMefPesoEspKnM3,
    LaminaMefDesfaseZMm,
    LaminaMefAnguloEjesDeg,
    LaminaMefTamanoMallaM,
    LaminaMefFactorAxil,
    LaminaMefFactorFlexion,
    LaminaMefFactorCortante,
    BibPerfReferencia,
    BibPerfSerie,
    BibPerfCantoHMm,
    BibPerfAnchoBMm,
    BibPerfEspAlmaTwMm,
    BibPerfEspAlaTfMm,
    CapasNombreActiva,
    CapasColorRgbHex,
    CapasPrefijoPilares,
    CapasPrefijoVigas,
    // Fase 23 (A-064): Campos adicionales de Paño y Carga Superficial
    CargaPanyoReferencia,
    CargaPanyoAnchoBandaIzq,
    CargaPanyoAnchoBandaDer,
    CargaPanyoCoefLinealA,
    CargaPanyoCoefLinealB,
    // Fase 23 (A-065): Campos numéricos de Viento 3D Global y Orografía
    Viento3dVelocidadVb,
    Viento3dAlturaPetoHp,
    Viento3dOrogAlturaCrestaH,
    Viento3dOrogLongBarloventoLu,
    Viento3dOrogLongSotaventoLd,
    Viento3dOrogDistanciaX
};

enum class GuiDropdownId {
    None,
    AceroLaminado,
    AceroConformado,
    HormigonPerfil,
    HormigonPilares,
    HormigonVigas,
    HormigonCimentacion,
    AceroBarras,
    AridoHormigon,
    AmbienteVigas,
    NormaHormigon,
    NormaAceroLaminado,
    NormaAceroConformado,
    NormaMadera,
    NormaAluminio,
    NormaSismo,
    MaderaClase,
    MaderaServicio,
    AluminioAleacion,
    FuegoResistenciaMin,
    EstadosLimiteNieve,
    // Fase 14 (A-036 / P-15.2 / T-021): Desplegables de diálogos modales de Barras
    BarraDescSerie,
    BarraDescPerfil,
    BarraDescMaterial,
    BarraDescDisposicionCompuesta,
    // Fase 14 (A-037 / P-15.3 / T-022): Desplegables de diálogos modales de Cargas
    CargaNudoHipotesis,
    CargaBarraHipotesis,
    CargaBarraTipo,
    CargaPanyoHipotesis,
    CargaPanyoAmbito,
    CargaLaminaHipotesis,
    CargaLaminaTipo,
    // Fase 14 (A-038 / P-15.4 / T-023): Desplegables del Generador de Pórticos
    GenPortTipologiaVano,
    GenPortSerieCorreas,
    GenPortAceroCorreas,
    GenPortFijacionCorreas,
    GenPortZonaNieve,
    GenPortZonaViento,
    GenPortAsperezaViento,
    // Fase 14 (A-039 / P-15.5 / T-024): Desplegables de Consulta 3D y Exportación a Disco
    Res3dMagnitudLamina,
    ExportFormatoFichero,
    // Fase 15 (A-040): Desplegable de diámetro de tornillos en Editor de Uniones
    UnionDiametroTornillo,
    // Fase 16 (A-044): Desplegables de Resistencia al Fuego
    FuegoClaseResistencia,
    FuegoTipoRevestimiento,
    // Fase 17 (A-047): Desplegables de Láminas MEF y Biblioteca de Perfiles
    LaminaMefMaterial,
    BibPerfSerieCombo,
    BibPerfPerfilCombo,
    // Fase 23 (A-064): Desplegable de Modo de Ley Variable en Carga Superficial
    CargaPanyoModoLey
};

struct ClickableRegion {
    RectPx rect{};
    std::string action_id;
    std::string label;
};

struct Win32GuiContext {
    AppWindow* app{nullptr};
    HWND hwnd_main{nullptr};
    HWND hwnd_area_dibujo{nullptr};
    HDC gl_hdc{nullptr};
    HGLRC gl_hrc{nullptr};

    // Fuentes GDI ClearType (Segoe UI)
    HFONT font_ui{nullptr};
    HFONT font_bold{nullptr};
    HFONT font_small{nullptr};
    HFONT font_mono{nullptr};
    HFONT font_title_lg{nullptr};

    // Estado de visualización interactiva 3D
    cad::RenderRepresentationMode render_mode{cad::RenderRepresentationMode::PerfilRealExtruido3d};
    bool show_deformed_3d{false};
    bool show_force_diagrams_3d{false};
    bool show_utilization_colors{true};
    bool show_loads_3d{true};
    bool show_connections_3d{true};
    bool show_report_modal{false};
    std::string report_modal_title;
    std::string report_modal_body;

    // Estado de edición de campos de texto/numéricos y desplegables en diálogos modales
    GuiEditField active_edit_field{GuiEditField::None};
    std::string edit_buffer;
    bool edit_replace_on_first_char{false};
    GuiDropdownId open_dropdown{GuiDropdownId::None};
    RectPx dropdown_anchor_rc{};

    // Estado de interacción ratón en viewport OpenGL
    bool dragging_orbit{false};
    bool dragging_pan{false};
    int last_mouse_x{0};
    int last_mouse_y{0};
    std::optional<cad::PickHit> selected_entity{};

    // Regiones interactivas registradas en el último repintado
    std::vector<ClickableRegion> hit_regions;
    int hover_mouse_x{-1};
    int hover_mouse_y{-1};
};

std::array<double, 16> Mat4ToOpenGLColMajor(const core::Mat4d& mat) noexcept {
    std::array<double, 16> out{};
    for (std::size_t col = 0; col < 4; ++col) {
        for (std::size_t row = 0; row < 4; ++row) {
            out[col * 4 + row] = mat.m[row][col];
        }
    }
    return out;
}

void GlColorFromRgbHex(std::uint32_t rgb, float alpha = 1.0f) noexcept {
    const float r = static_cast<float>((rgb >> 16) & 0xFF) / 255.0f;
    const float g = static_cast<float>((rgb >> 8) & 0xFF) / 255.0f;
    const float b = static_cast<float>(rgb & 0xFF) / 255.0f;
    glColor4f(r, g, b, alpha);
}

void DrawBox3dWireAndSolid(const core::Vec3d& c, double dx, double dy, double dz, std::uint32_t rgb, float alpha = 0.85f) {
    const double hx = 0.5 * dx;
    const double hy = 0.5 * dy;
    const double hz = 0.5 * dz;
    const core::Vec3d v[8] = {
        {c.x - hx, c.y - hy, c.z - hz},
        {c.x + hx, c.y - hy, c.z - hz},
        {c.x + hx, c.y + hy, c.z - hz},
        {c.x - hx, c.y + hy, c.z - hz},
        {c.x - hx, c.y - hy, c.z + hz},
        {c.x + hx, c.y - hy, c.z + hz},
        {c.x + hx, c.y + hy, c.z + hz},
        {c.x - hx, c.y + hy, c.z + hz}
    };
    const int faces[6][4] = {
        {0, 1, 2, 3}, {4, 5, 6, 7},
        {0, 1, 5, 4}, {2, 3, 7, 6},
        {1, 2, 6, 5}, {3, 0, 4, 7}
    };
    const float shade[6] = {0.70f, 1.00f, 0.88f, 0.80f, 0.92f, 0.76f};

    glBegin(GL_QUADS);
    for (int f = 0; f < 6; ++f) {
        const float r = (static_cast<float>((rgb >> 16) & 0xFF) / 255.0f) * shade[f];
        const float g = (static_cast<float>((rgb >> 8) & 0xFF) / 255.0f) * shade[f];
        const float b = (static_cast<float>(rgb & 0xFF) / 255.0f) * shade[f];
        glColor4f(r, g, b, alpha);
        for (int k = 0; k < 4; ++k) {
            const auto& pt = v[faces[f][k]];
            glVertex3d(pt.x, pt.y, pt.z);
        }
    }
    glEnd();

    const int edges[12][2] = {
        {0,1},{1,2},{2,3},{3,0},
        {4,5},{5,6},{6,7},{7,4},
        {0,4},{1,5},{2,6},{3,7}
    };
    glColor4f(0.12f, 0.16f, 0.22f, 0.9f);
    glBegin(GL_LINES);
    for (const auto& e : edges) {
        glVertex3d(v[e[0]].x, v[e[0]].y, v[e[0]].z);
        glVertex3d(v[e[1]].x, v[e[1]].y, v[e[1]].z);
    }
    glEnd();
}

void RenderOpenGLViewport(Win32GuiContext* ctx, int width, int height) {
    if (!ctx || !ctx->app || !ctx->gl_hdc || !ctx->gl_hrc || width <= 0 || height <= 0) {
        return;
    }
    wglMakeCurrent(ctx->gl_hdc, ctx->gl_hrc);
    glViewport(0, 0, width, height);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    const auto bg = ctx->app->palette().color_fondo_vista_segun_tema();
    glClearColor(bg.r / 255.0f, bg.g / 255.0f, bg.b / 255.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    auto* av = ctx->app->mdi_manager().active_view_mut();
    if (!av) {
        SwapBuffers(ctx->gl_hdc);
        return;
    }
    av->rect.width = width;
    av->rect.height = height;

    const auto proj_gl = Mat4ToOpenGLColMajor(av->camera.projection_matrix(width, height));
    const auto view_gl = Mat4ToOpenGLColMajor(av->camera.view_matrix());

    glMatrixMode(GL_PROJECTION);
    glLoadMatrixd(proj_gl.data());
    glMatrixMode(GL_MODELVIEW);
    glLoadMatrixd(view_gl.data());

    const bool dark = ctx->app->is_dark_mode();

    // 1. Rejilla del plano de referencia Z = cota_trabajo_actual_m y triedro de ejes globales (X rojo, Y verde, Z azul)
    const double z_work = ctx->app->cota_trabajo_actual_m();
    glLineWidth(1.0f);
    glBegin(GL_LINES);
    if (dark) {
        glColor4f(0.26f, 0.30f, 0.36f, 0.75f);
    } else {
        glColor4f(0.76f, 0.79f, 0.83f, 0.85f);
    }
    for (int i = -4; i <= 24; i += 2) {
        glVertex3d(static_cast<double>(i), -4.0, z_work);
        glVertex3d(static_cast<double>(i), 18.0, z_work);
    }
    for (int j = -4; j <= 18; j += 2) {
        glVertex3d(-4.0, static_cast<double>(j), z_work);
        glVertex3d(24.0, static_cast<double>(j), z_work);
    }
    glEnd();

    glLineWidth(2.5f);
    glBegin(GL_LINES);
    // Eje X global (Rojo)
    glColor3f(0.88f, 0.18f, 0.18f);
    glVertex3d(0.0, 0.0, 0.01);
    glVertex3d(2.5, 0.0, 0.01);
    // Eje Y global (Verde)
    glColor3f(0.16f, 0.72f, 0.24f);
    glVertex3d(0.0, 0.0, 0.01);
    glVertex3d(0.0, 2.5, 0.01);
    // Eje Z global (Azul)
    glColor3f(0.18f, 0.42f, 0.92f);
    glVertex3d(0.0, 0.0, 0.01);
    glVertex3d(0.0, 0.0, 2.5);
    glEnd();
    glLineWidth(1.0f);

    const auto& obra = ctx->app->obra();
    const auto cat_filter = ctx->app->build_category_filter();
    const auto& pref = ctx->app->docking().panel_preferencias();

    // Mapa rápido de color por aprovechamiento de barra
    auto find_bar_util_rgb = [&](std::uint32_t bar_id) -> std::optional<std::uint32_t> {
        if (!ctx->show_utilization_colors) {
            return std::nullopt;
        }
        for (const auto& u : ctx->app->last_utilization_colors()) {
            if (u.barra_id == bar_id) {
                return u.color_rgb;
            }
        }
        return std::nullopt;
    };

    // 2. Si estamos en la solapa Cimentación (o si hay cimentación generada), dibujar Zapatas, Encepados, Pilotes y Vigas
    if (ctx->app->active_solapa() == model::SolapaActiva::Cimentacion || !ctx->app->last_foundation_model().zapatas.empty()) {
        const auto& fm = ctx->app->last_foundation_model();
        const float alpha_cim = (ctx->app->active_solapa() == model::SolapaActiva::Cimentacion) ? 0.88f : 0.55f;
        const auto scene3d = foundation::FoundationEngine::build_3d_scene(fm);
        for (const auto& blk : scene3d.bloques_hormigon) {
            DrawBox3dWireAndSolid(
                blk.centro_m,
                blk.dimensiones_m.x, blk.dimensiones_m.y, blk.dimensiones_m.z,
                (blk.color_rgba >> 8) & 0xFFFFFFu, alpha_cim);
        }
        if (ctx->app->active_solapa() == model::SolapaActiva::Cimentacion) {
            // Dibujar barras de armadura 3D de las zapatas y vigas de cimentación
            glLineWidth(1.6f);
            glBegin(GL_LINES);
            for (const auto& rb : scene3d.barras_armadura_3d) {
                GlColorFromRgbHex(0xDC2626, 0.95f);
                for (std::size_t i = 0; i + 1 < rb.polilinea_m.size(); ++i) {
                    glVertex3d(rb.polilinea_m[i].x, rb.polilinea_m[i].y, rb.polilinea_m[i].z);
                    glVertex3d(rb.polilinea_m[i + 1].x, rb.polilinea_m[i + 1].y, rb.polilinea_m[i + 1].z);
                }
            }
            glEnd();
            glLineWidth(1.0f);
        }
    }

    // 3. Renderizar escena 3D de Estructura usando SceneTessellator (Alámbrico, HLR o Perfil Real Extruido 3D)
    const bool use_layer_cols = ctx->app->representar_usando_colores_capas();
    const auto tess = ctx->app->scene_tessellator().build_scene(
        obra,
        av->camera,
        width,
        height,
        ctx->render_mode,
        cat_filter,
        pref.mostrar_ejes_locales,
        true,
        &ctx->app->dimensions(),
        use_layer_cols);

    // Láminas MEF (superficies con relleno sólido translúcido)
    if (pref.dibujar_laminas_con_relleno && !tess.surface_triangles.empty()) {
        glBegin(GL_TRIANGLES);
        for (const auto& tri : tess.surface_triangles) {
            std::uint32_t tri_col = tri.color_rgb;
            if ((ctx->selected_entity && ctx->selected_entity->kind == cad::EntityKind::Lamina &&
                 ctx->selected_entity->entity_id == tri.entity_id) ||
                ctx->app->is_entity_selected(cad::EntityKind::Lamina, tri.entity_id)) {
                tri_col = 0x00E5FF;
            }
            GlColorFromRgbHex(tri_col, 0.35f);
            glVertex3d(tri.v0.x, tri.v0.y, tri.v0.z);
            glVertex3d(tri.v1.x, tri.v1.y, tri.v1.z);
            glVertex3d(tri.v2.x, tri.v2.y, tri.v2.z);
        }
        glEnd();
    }

    // Fase 23 (A-064): Paños de reparto de cargas (`Panyo3d`) con sombreado translúcido diferenciado,
    // flechas interiores de dirección de reparto y marcas de exclusión tributaria en barras interiores
    if (!tess.panyo_surface_triangles.empty()) {
        glBegin(GL_TRIANGLES);
        for (const auto& tri : tess.panyo_surface_triangles) {
            std::uint32_t tri_col = tri.color_rgb;
            float alpha_pan = pref.dibujar_laminas_con_relleno ? 0.22f : 0.12f;
            if ((ctx->selected_entity && ctx->selected_entity->kind == cad::EntityKind::Panyo &&
                 ctx->selected_entity->entity_id == tri.entity_id) ||
                ctx->app->is_entity_selected(cad::EntityKind::Panyo, tri.entity_id)) {
                tri_col = 0x00E5FF;
                alpha_pan = 0.36f;
            }
            GlColorFromRgbHex(tri_col, alpha_pan);
            glVertex3d(tri.v0.x, tri.v0.y, tri.v0.z);
            glVertex3d(tri.v1.x, tri.v1.y, tri.v1.z);
            glVertex3d(tri.v2.x, tri.v2.y, tri.v2.z);
        }
        glEnd();
    }
    if (!tess.panyo_direction_segments.empty()) {
        glLineWidth(2.0f);
        glBegin(GL_LINES);
        for (const auto& seg : tess.panyo_direction_segments) {
            GlColorFromRgbHex(seg.color_rgb, 0.92f);
            glVertex3d(seg.p0.x, seg.p0.y, seg.p0.z);
            glVertex3d(seg.p1.x, seg.p1.y, seg.p1.z);
        }
        glEnd();
        glLineWidth(1.0f);
    }
    if (!tess.excluded_tributary_bar_segments.empty()) {
        glLineWidth(2.2f);
        glBegin(GL_LINES);
        for (const auto& seg : tess.excluded_tributary_bar_segments) {
            GlColorFromRgbHex(seg.color_rgb, 0.95f);
            glVertex3d(seg.p0.x, seg.p0.y, seg.p0.z);
            glVertex3d(seg.p1.x, seg.p1.y, seg.p1.z);
        }
        glEnd();
        glLineWidth(1.0f);
    }

    // Perfiles reales extruidos en 3D con sombreado direccional por normales
    if (ctx->render_mode == cad::RenderRepresentationMode::PerfilRealExtruido3d) {
        const core::Vec3d light_dir = core::Vec3d{0.45, -0.60, 0.66}.normalized();
        glBegin(GL_TRIANGLES);
        for (const auto& mesh : tess.extruded_bar_meshes) {
            std::uint32_t base_rgb = 0x3B74C4;
            if (use_layer_cols) {
                if (const auto* b = obra.find_barra(mesh.barra_id)) {
                    if (const auto* capa = obra.find_capa(b->capa_id)) {
                        base_rgb = capa->color_rgb;
                    }
                }
            } else if (auto util_c = find_bar_util_rgb(mesh.barra_id)) {
                base_rgb = *util_c;
            }
            if ((ctx->selected_entity && ctx->selected_entity->kind == cad::EntityKind::Barra &&
                 ctx->selected_entity->entity_id == mesh.barra_id) ||
                ctx->app->is_entity_selected(cad::EntityKind::Barra, mesh.barra_id)) {
                base_rgb = 0x00E5FF;
            }
            const float br = static_cast<float>((base_rgb >> 16) & 0xFF) / 255.0f;
            const float bg_c = static_cast<float>((base_rgb >> 8) & 0xFF) / 255.0f;
            const float bb = static_cast<float>(base_rgb & 0xFF) / 255.0f;

            for (std::size_t t = 0; t < mesh.triangle_indices.size(); ++t) {
                const auto& idx = mesh.triangle_indices[t];
                const core::Vec3d n = (t < mesh.normals.size()) ? mesh.normals[t] : core::Vec3d{0.0, 0.0, 1.0};
                const float lambert = static_cast<float>(0.55 + 0.45 * std::abs(n.dot(light_dir)));
                glColor4f(std::min(1.0f, br * lambert),
                          std::min(1.0f, bg_c * lambert),
                          std::min(1.0f, bb * lambert),
                          0.96f);
                glVertex3d(mesh.vertices[idx[0]].x, mesh.vertices[idx[0]].y, mesh.vertices[idx[0]].z);
                glVertex3d(mesh.vertices[idx[1]].x, mesh.vertices[idx[1]].y, mesh.vertices[idx[1]].z);
                glVertex3d(mesh.vertices[idx[2]].x, mesh.vertices[idx[2]].y, mesh.vertices[idx[2]].z);
            }
        }
        glEnd();

        // Aristas de contorno para nitidez CAD
        glColor4f(0.10f, 0.14f, 0.20f, 0.70f);
        glBegin(GL_LINES);
        for (const auto& mesh : tess.extruded_bar_meshes) {
            for (const auto& edge : mesh.contour_edges) {
                glVertex3d(edge.p0.x, edge.p0.y, edge.p0.z);
                glVertex3d(edge.p1.x, edge.p1.y, edge.p1.z);
            }
        }
        glEnd();
    } else if (ctx->render_mode == cad::RenderRepresentationMode::LineaOcultaHlr) {
        glLineWidth(1.6f);
        glBegin(GL_LINES);
        for (const auto& seg : tess.hlr_output.visible_segments) {
            const auto util_c = use_layer_cols ? std::nullopt : find_bar_util_rgb(seg.entity_id);
            GlColorFromRgbHex(util_c.value_or(seg.color_rgb), 1.0f);
            glVertex3d(seg.p0.x, seg.p0.y, seg.p0.z);
            glVertex3d(seg.p1.x, seg.p1.y, seg.p1.z);
        }
        glEnd();
        glLineWidth(1.0f);
    }

    // Ejes alámbricos, símbolos de apoyo y ejes locales
    glLineWidth(ctx->render_mode == cad::RenderRepresentationMode::AlambricoUnifilar ? 2.4f : 1.2f);
    glBegin(GL_LINES);
    for (const auto& seg : tess.wireframe_segments) {
        std::uint32_t col = seg.color_rgb;
        if (!use_layer_cols) {
            if (auto util_c = find_bar_util_rgb(seg.entity_id)) {
                col = *util_c;
            }
        }
        if ((ctx->selected_entity && ctx->selected_entity->kind == cad::EntityKind::Barra &&
             ctx->selected_entity->entity_id == seg.entity_id) ||
            ctx->app->is_entity_selected(cad::EntityKind::Barra, seg.entity_id)) {
            col = 0x00E5FF;
        }
        GlColorFromRgbHex(col, 1.0f);
        glVertex3d(seg.p0.x, seg.p0.y, seg.p0.z);
        glVertex3d(seg.p1.x, seg.p1.y, seg.p1.z);
    }
    for (const auto& seg : tess.support_symbol_segments) {
        GlColorFromRgbHex(seg.color_rgb, 1.0f);
        glVertex3d(seg.p0.x, seg.p0.y, seg.p0.z);
        glVertex3d(seg.p1.x, seg.p1.y, seg.p1.z);
    }
    for (const auto& seg : tess.local_axes_segments) {
        GlColorFromRgbHex(seg.color_rgb, 1.0f);
        glVertex3d(seg.p0.x, seg.p0.y, seg.p0.z);
        glVertex3d(seg.p1.x, seg.p1.y, seg.p1.z);
    }
    for (const auto& seg : tess.dimension_segments) {
        GlColorFromRgbHex(seg.color_rgb, 1.0f);
        glVertex3d(seg.p0.x, seg.p0.y, seg.p0.z);
        glVertex3d(seg.p1.x, seg.p1.y, seg.p1.z);
    }
    glEnd();
    glLineWidth(1.0f);

    // 4. Nudos visibles como puntos destacados
    if (cat_filter.nudos_visible) {
        glPointSize(6.5f);
        glBegin(GL_POINTS);
        for (const auto& n : obra.estructura().nudos) {
            if ((ctx->selected_entity && ctx->selected_entity->kind == cad::EntityKind::Nudo &&
                 ctx->selected_entity->entity_id == n.id) ||
                ctx->app->is_entity_selected(cad::EntityKind::Nudo, n.id)) {
                glColor3f(0.0f, 0.95f, 1.0f);
            } else if (n.vinc_ext != model::VinculacionExterior::Libre) {
                glColor3f(0.85f, 0.22f, 0.18f);
            } else {
                glColor3f(0.15f, 0.25f, 0.45f);
            }
            glVertex3d(n.pos.x, n.pos.y, n.pos.z);
        }
        glEnd();
        glPointSize(1.0f);
    }

    // 5. Dibujar Placas de Anclaje y Uniones en 3D si están activas
    if (ctx->show_connections_3d) {
        for (const auto& bp : ctx->app->last_baseplates()) {
            if (const auto* n = obra.find_nudo(bp.nudo_id)) {
                DrawBox3dWireAndSolid(
                    {n->pos.x, n->pos.y, n->pos.z + 0.015},
                    bp.ancho_lx_mm * 0.001,
                    bp.largo_ly_mm * 0.001,
                    std::max(0.025, bp.espesor_e_mm * 0.001),
                    0xD97706, 0.92f);
            }
        }
        for (const auto& u : ctx->app->last_connections()) {
            if (const auto* n = obra.find_nudo(u.nudo_id)) {
                DrawBox3dWireAndSolid(
                    n->pos,
                    0.34, 0.34, 0.34,
                    u.cumple_global ? 0x0284C7 : 0xDC2626, 0.70f);
            }
        }
    }

    // 6. Fase 23 (A-064): Visualización 3D completa de Cargas por Hipótesis Activa
    //    (Prismas extruidos, cortinas lineales, flechas direccionales para Nudos, Barras, Paños y Láminas MEF)
    if (ctx->show_loads_3d && obra.estructura().config_vis_cargas.mostrar_cargas_visibles) {
        const auto loads_3d = ctx->app->build_active_loads_3d_scene();
        if (pref.dibujar_cargas_con_relleno && !loads_3d.prism_triangles.empty()) {
            glBegin(GL_TRIANGLES);
            for (const auto& tri : loads_3d.prism_triangles) {
                GlColorFromRgbHex(tri.color_rgb, 0.26f);
                glVertex3d(tri.v0.x, tri.v0.y, tri.v0.z);
                glVertex3d(tri.v1.x, tri.v1.y, tri.v1.z);
                glVertex3d(tri.v2.x, tri.v2.y, tri.v2.z);
            }
            glEnd();
        }
        if (!loads_3d.prism_wire_segments.empty()) {
            glLineWidth(1.5f);
            glBegin(GL_LINES);
            for (const auto& seg : loads_3d.prism_wire_segments) {
                GlColorFromRgbHex(seg.color_rgb, 0.88f);
                glVertex3d(seg.p0.x, seg.p0.y, seg.p0.z);
                glVertex3d(seg.p1.x, seg.p1.y, seg.p1.z);
            }
            glEnd();
        }
        if (!loads_3d.arrow_segments.empty()) {
            glLineWidth(2.1f);
            glBegin(GL_LINES);
            for (const auto& seg : loads_3d.arrow_segments) {
                GlColorFromRgbHex(seg.color_rgb, 0.96f);
                glVertex3d(seg.p0.x, seg.p0.y, seg.p0.z);
                glVertex3d(seg.p1.x, seg.p1.y, seg.p1.z);
            }
            glEnd();
        }
        glLineWidth(1.0f);
    }

    // 7. Superponer Deformada 3D (o Fotograma Animado en Tiempo Real A-048) si está activa
    if (ctx->show_deformed_3d && !ctx->app->active_animated_deformed_scene().barras_deformadas.empty()) {
        const auto& def_scene = ctx->app->active_animated_deformed_scene();
        glLineWidth(2.6f);
        glBegin(GL_LINES);
        for (const auto& bd : def_scene.barras_deformadas) {
            for (std::size_t i = 0; i + 1 < bd.puntos.size(); ++i) {
                GlColorFromRgbHex(bd.puntos[i].color_rgb, 0.95f);
                glVertex3d(bd.puntos[i].pos_deformada_escalada_m.x,
                           bd.puntos[i].pos_deformada_escalada_m.y,
                           bd.puntos[i].pos_deformada_escalada_m.z);
                GlColorFromRgbHex(bd.puntos[i + 1].color_rgb, 0.95f);
                glVertex3d(bd.puntos[i + 1].pos_deformada_escalada_m.x,
                           bd.puntos[i + 1].pos_deformada_escalada_m.y,
                           bd.puntos[i + 1].pos_deformada_escalada_m.z);
            }
        }
        glEnd();
        glLineWidth(1.0f);
    }

    // 8. Superponer Diagramas de Esfuerzos 3D en Barras (My / Vz / N) si están activos
    if (ctx->show_force_diagrams_3d && !ctx->app->last_bar_diagrams().empty()) {
        for (const auto& diag : ctx->app->last_bar_diagrams()) {
            const auto& pts = diag.curva_principal_o_max;
            if (pref.dibujar_cargas_con_relleno && pts.size() >= 2) {
                glBegin(GL_QUADS);
                for (std::size_t i = 0; i + 1 < pts.size(); ++i) {
                    GlColorFromRgbHex(pts[i].color_rgb, 0.38f);
                    glVertex3d(pts[i].punto_directriz_3d.x, pts[i].punto_directriz_3d.y, pts[i].punto_directriz_3d.z);
                    glVertex3d(pts[i].punto_diagrama_3d.x, pts[i].punto_diagrama_3d.y, pts[i].punto_diagrama_3d.z);
                    GlColorFromRgbHex(pts[i + 1].color_rgb, 0.38f);
                    glVertex3d(pts[i + 1].punto_diagrama_3d.x, pts[i + 1].punto_diagrama_3d.y, pts[i + 1].punto_diagrama_3d.z);
                    glVertex3d(pts[i + 1].punto_directriz_3d.x, pts[i + 1].punto_directriz_3d.y, pts[i + 1].punto_directriz_3d.z);
                }
                glEnd();
            }
            glLineWidth(2.0f);
            glBegin(GL_LINES);
            for (std::size_t i = 0; i + 1 < pts.size(); ++i) {
                GlColorFromRgbHex(pts[i].color_rgb, 0.95f);
                glVertex3d(pts[i].punto_diagrama_3d.x, pts[i].punto_diagrama_3d.y, pts[i].punto_diagrama_3d.z);
                GlColorFromRgbHex(pts[i + 1].color_rgb, 0.95f);
                glVertex3d(pts[i + 1].punto_diagrama_3d.x, pts[i + 1].punto_diagrama_3d.y, pts[i + 1].punto_diagrama_3d.z);
            }
            glEnd();
            glLineWidth(1.0f);
        }
    }

    // 8.1 Fase 14 (A-039): Superponer Mapa de Isovalores en Láminas MEF y Vectores de Reacciones en Apoyos
    const auto& iso_map = ctx->app->last_shell_isovalues();
    if (!iso_map.triangulos.empty() && ctx->app->dlg_consulta_resultados_3d().mostrar_isovalores_laminas()) {
        glBegin(GL_TRIANGLES);
        for (const auto& tri : iso_map.triangulos) {
            for (int v = 0; v < 3; ++v) {
                GlColorFromRgbHex(tri.colores_vertices_rgb[v], 0.78f);
                glVertex3d(tri.vertices_3d[v].x, tri.vertices_3d[v].y, tri.vertices_3d[v].z + 0.008);
            }
        }
        glEnd();
        if (iso_map.mostrar_isolineas && !iso_map.isolineas.empty()) {
            glLineWidth(1.8f);
            for (const auto& curve : iso_map.isolineas) {
                GlColorFromRgbHex(curve.color_rgb, 0.95f);
                glBegin(GL_LINE_STRIP);
                for (const auto& pt : curve.puntos_3d) {
                    glVertex3d(pt.x, pt.y, pt.z + 0.012);
                }
                glEnd();
            }
            glLineWidth(1.0f);
        }
    }
    if (!ctx->app->last_support_reactions().empty() &&
        ctx->app->dlg_consulta_resultados_3d().mostrar_reacciones_apoyos()) {
        glLineWidth(2.6f);
        glColor4f(0.10f, 0.78f, 0.35f, 0.95f);
        glBegin(GL_LINES);
        for (const auto& rx : ctx->app->last_support_reactions()) {
            glVertex3d(rx.posicion_nudo_3d.x, rx.posicion_nudo_3d.y, rx.posicion_nudo_3d.z);
            glVertex3d(rx.extremo_flecha_fuerza_3d.x, rx.extremo_flecha_fuerza_3d.y, rx.extremo_flecha_fuerza_3d.z);
        }
        glEnd();
        glLineWidth(1.0f);
    }

    // 9. Fase 14 (A-035): Marcador visual de captura (Snap), Línea Guía Rubber-Band 3D y Contorno Poligonal en Curso
    const auto& dstate = ctx->app->drawing_state();
    glDisable(GL_DEPTH_TEST);

    // 9.1 Línea guía Rubber-Band 3D en `Barra_Nueva`, `Nudo_Mover` o `nueva_viga_atado` / `nueva_viga_centradora`
    if (dstate.has_step1_point) {
        const core::Vec3d& p0 = dstate.step1_world_pos;
        const core::Vec3d& p1 = dstate.current_cursor_world;

        // Sombra proyectada sobre el plano de trabajo Z = z_work para referencia espacial 3D
        glLineWidth(1.2f);
        glColor4f(0.45f, 0.52f, 0.62f, 0.65f);
        glBegin(GL_LINES);
        glVertex3d(p0.x, p0.y, z_work);
        glVertex3d(p1.x, p1.y, z_work);
        glVertex3d(p0.x, p0.y, z_work);
        glVertex3d(p0.x, p0.y, p0.z);
        glVertex3d(p1.x, p1.y, z_work);
        glVertex3d(p1.x, p1.y, p1.z);
        glEnd();

        // Línea guía principal Rubber-Band 3D (Naranja/Ámbar CYPE o Cian brillante)
        glLineWidth(2.6f);
        glColor4f(1.0f, 0.55f, 0.0f, 0.96f);
        glBegin(GL_LINES);
        glVertex3d(p0.x, p0.y, p0.z);
        glVertex3d(p1.x, p1.y, p1.z);
        glEnd();

        // Punto ancla inicial destacado
        glPointSize(8.0f);
        glBegin(GL_POINTS);
        glColor3f(1.0f, 0.35f, 0.0f);
        glVertex3d(p0.x, p0.y, p0.z);
        glEnd();
        glPointSize(1.0f);
        glLineWidth(1.0f);
    }

    // 9.2 Previsualización del contorno poligonal multiclic en `Lamina_Nueva` y `Panyo_Nuevo`
    if (!dstate.polygon_vertices.empty()) {
        const auto& verts = dstate.polygon_vertices;
        if (verts.size() >= 2) {
            glColor4f(0.15f, 0.68f, 0.92f, 0.24f);
            glBegin(GL_TRIANGLE_FAN);
            for (const auto& v : verts) {
                glVertex3d(v.x, v.y, v.z);
            }
            glVertex3d(dstate.current_cursor_world.x, dstate.current_cursor_world.y, dstate.current_cursor_world.z);
            glEnd();
        }

        glLineWidth(2.4f);
        glColor4f(0.05f, 0.72f, 0.95f, 0.95f);
        glBegin(GL_LINE_STRIP);
        for (const auto& v : verts) {
            glVertex3d(v.x, v.y, v.z);
        }
        glVertex3d(dstate.current_cursor_world.x, dstate.current_cursor_world.y, dstate.current_cursor_world.z);
        if (verts.size() >= 2) {
            glColor4f(0.05f, 0.72f, 0.95f, 0.45f);
            glVertex3d(verts.front().x, verts.front().y, verts.front().z);
        }
        glEnd();

        glPointSize(dstate.snapped_to_first_polygon_vertex ? 11.0f : 7.5f);
        glBegin(GL_POINTS);
        for (std::size_t i = 0; i < verts.size(); ++i) {
            if (i == 0) {
                if (dstate.snapped_to_first_polygon_vertex) {
                    glColor3f(0.15f, 1.0f, 0.40f);
                } else {
                    glColor3f(0.10f, 0.90f, 0.35f); // Primer vértice de cierre en verde
                }
            } else {
                glColor3f(0.05f, 0.78f, 1.0f);
            }
            glVertex3d(verts[i].x, verts[i].y, verts[i].z);
        }
        glEnd();
        glPointSize(1.0f);
        glLineWidth(1.0f);
    }

    // 9.2b Fase 23 (A-064): Línea guía interactiva de orientación de `direccion_reparto` tras cerrar un `Panyo3d`
    if (dstate.awaiting_panyo_dir_reparto && dstate.pending_panyo_id != 0) {
        if (const auto* pan = obra.find_panyo(dstate.pending_panyo_id)) {
            if (!pan->vertices.empty()) {
                core::Vec3d centroid{0.0, 0.0, 0.0};
                for (const auto& v : pan->vertices) {
                    centroid = centroid + v;
                }
                centroid = centroid * (1.0 / static_cast<double>(pan->vertices.size()));
                glLineWidth(2.6f);
                glColor4f(0.20f, 0.95f, 0.35f, 0.96f);
                glBegin(GL_LINES);
                glVertex3d(centroid.x, centroid.y, centroid.z + 0.02);
                glVertex3d(dstate.current_cursor_world.x, dstate.current_cursor_world.y, dstate.current_cursor_world.z + 0.02);
                glEnd();
                glPointSize(8.5f);
                glBegin(GL_POINTS);
                glVertex3d(centroid.x, centroid.y, centroid.z + 0.02);
                glEnd();
                glPointSize(1.0f);
                glLineWidth(1.0f);
            }
        }
    }

    // 9.3 Marcador visual de Snap 3D (Cuadrado = Extremo, Triángulo = Punto Medio, Cruz = Intersección/Rejilla, Rombo = Perpendicular)
    if (!ctx->app->active_receptor_id().empty() || dstate.current_snap.hit) {
        const core::Vec3d& sp = dstate.current_cursor_world;
        const double px_scale = av->camera.world_units_per_pixel(width, height);
        const double r = std::max(0.12, px_scale * 7.5);
        const core::Vec3d right_v = av->camera.right_dir() * r;
        const core::Vec3d up_v = av->camera.up_dir() * r;

        glLineWidth(2.2f);
        if (dstate.current_snap.hit) {
            switch (dstate.current_snap.type) {
                case cad::SnapType::Extremo:
                case cad::SnapType::PlantillaDxf: {
                    // Cuadrado amarillo/naranja (Snap Extremo)
                    glColor3f(1.0f, 0.75f, 0.0f);
                    glBegin(GL_LINE_LOOP);
                    glVertex3d(sp.x - right_v.x - up_v.x, sp.y - right_v.y - up_v.y, sp.z - right_v.z - up_v.z);
                    glVertex3d(sp.x + right_v.x - up_v.x, sp.y + right_v.y - up_v.y, sp.z + right_v.z - up_v.z);
                    glVertex3d(sp.x + right_v.x + up_v.x, sp.y + right_v.y + up_v.y, sp.z + right_v.z + up_v.z);
                    glVertex3d(sp.x - right_v.x + up_v.x, sp.y - right_v.y + up_v.y, sp.z - right_v.z + up_v.z);
                    glEnd();
                    break;
                }
                case cad::SnapType::PuntoMedio: {
                    // Triángulo verde brillante (Snap Punto Medio)
                    glColor3f(0.10f, 0.88f, 0.35f);
                    glBegin(GL_LINE_LOOP);
                    glVertex3d(sp.x - right_v.x - up_v.x, sp.y - right_v.y - up_v.y, sp.z - right_v.z - up_v.z);
                    glVertex3d(sp.x + right_v.x - up_v.x, sp.y + right_v.y - up_v.y, sp.z + right_v.z - up_v.z);
                    glVertex3d(sp.x + up_v.x * 1.15,      sp.y + up_v.y * 1.15,      sp.z + up_v.z * 1.15);
                    glEnd();
                    break;
                }
                case cad::SnapType::Perpendicular: {
                    // Símbolo de ángulo recto magenta (Snap Perpendicular)
                    glColor3f(0.92f, 0.25f, 0.85f);
                    glBegin(GL_LINE_STRIP);
                    glVertex3d(sp.x - right_v.x, sp.y - right_v.y, sp.z - right_v.z);
                    glVertex3d(sp.x - right_v.x - up_v.x, sp.y - right_v.y - up_v.y, sp.z - right_v.z - up_v.z);
                    glVertex3d(sp.x + up_v.x, sp.y + up_v.y, sp.z + up_v.z);
                    glEnd();
                    break;
                }
                case cad::SnapType::Interseccion: {
                    // Aspa en X roja/naranja (Snap Intersección)
                    glColor3f(1.0f, 0.30f, 0.20f);
                    glBegin(GL_LINES);
                    glVertex3d(sp.x - right_v.x - up_v.x, sp.y - right_v.y - up_v.y, sp.z - right_v.z - up_v.z);
                    glVertex3d(sp.x + right_v.x + up_v.x, sp.y + right_v.y + up_v.y, sp.z + right_v.z + up_v.z);
                    glVertex3d(sp.x - right_v.x + up_v.x, sp.y - right_v.y + up_v.y, sp.z - right_v.z + up_v.z);
                    glVertex3d(sp.x + right_v.x - up_v.x, sp.y + right_v.y - up_v.y, sp.z + right_v.z - up_v.z);
                    glEnd();
                    break;
                }
                default: {
                    // Cruz cian para Snap Rejilla / Rastreo Polar / Más cercano
                    glColor3f(0.0f, 0.82f, 0.96f);
                    glBegin(GL_LINES);
                    glVertex3d(sp.x - right_v.x, sp.y - right_v.y, sp.z - right_v.z);
                    glVertex3d(sp.x + right_v.x, sp.y + right_v.y, sp.z + right_v.z);
                    glVertex3d(sp.x - up_v.x, sp.y - up_v.y, sp.z - up_v.z);
                    glVertex3d(sp.x + up_v.x, sp.y + up_v.y, sp.z + up_v.z);
                    glEnd();
                    break;
                }
            }
        } else {
            // Cursor cruz 3D sobre el plano de trabajo activo
            glColor4f(0.20f, 0.65f, 0.95f, 0.85f);
            glBegin(GL_LINES);
            glVertex3d(sp.x - right_v.x, sp.y - right_v.y, sp.z - right_v.z);
            glVertex3d(sp.x + right_v.x, sp.y + right_v.y, sp.z + right_v.z);
            glVertex3d(sp.x - up_v.x, sp.y - up_v.y, sp.z - up_v.z);
            glVertex3d(sp.x + up_v.x, sp.y + up_v.y, sp.z + up_v.z);
            glEnd();
        }
        glLineWidth(1.0f);
    }

    // 9.4 Fase 15 (A-041): Marcador 3D del Cursor Puntual de Lectura sobre Barras (`mar3dbarra_esfuerzos_en_posicion`)
    if (ctx->app->last_bar_cursor_reading().has_value()) {
        const auto& cur = *ctx->app->last_bar_cursor_reading();
        const double px_scale = av->camera.world_units_per_pixel(width, height);
        const double r = std::max(0.18, px_scale * 10.0);
        const core::Vec3d right_v = av->camera.right_dir() * r;
        const core::Vec3d up_v = av->camera.up_dir() * r;
        const core::Vec3d& p = cur.coordenada_3d_m;

        glLineWidth(2.6f);
        glColor3f(1.0f, 0.18f, 0.55f);
        glBegin(GL_LINE_LOOP);
        glVertex3d(p.x - right_v.x, p.y - right_v.y, p.z - right_v.z);
        glVertex3d(p.x - up_v.x,    p.y - up_v.y,    p.z - up_v.z);
        glVertex3d(p.x + right_v.x, p.y + right_v.y, p.z + right_v.z);
        glVertex3d(p.x + up_v.x,    p.y + up_v.y,    p.z + up_v.z);
        glEnd();
        glPointSize(9.0f);
        glBegin(GL_POINTS);
        glColor3f(1.0f, 0.90f, 0.10f);
        glVertex3d(p.x, p.y, p.z);
        glEnd();
        glPointSize(1.0f);
        glLineWidth(1.0f);
    }

    // 9.5 Fase 16 (A-043 / A-045): Renderizado 3D en OpenGL de Cotas Lineales (`DimensionSystem`) y Límites de Cimentación (`LimiteCimentacion`)
    if (ctx->app->dimensions().global_visibility() && !ctx->app->dimensions().dimensions().empty()) {
        glLineWidth(1.8f);
        glColor3f(0.15f, 0.90f, 0.55f);
        glBegin(GL_LINES);
        for (const auto& dim : ctx->app->dimensions().dimensions()) {
            if (!dim.visible) continue;
            glVertex3d(dim.witness1_start.x, dim.witness1_start.y, dim.witness1_start.z);
            glVertex3d(dim.witness1_end.x,   dim.witness1_end.y,   dim.witness1_end.z);
            glVertex3d(dim.witness2_start.x, dim.witness2_start.y, dim.witness2_start.z);
            glVertex3d(dim.witness2_end.x,   dim.witness2_end.y,   dim.witness2_end.z);
            glVertex3d(dim.dim_line_start.x, dim.dim_line_start.y, dim.dim_line_start.z);
            glVertex3d(dim.dim_line_end.x,   dim.dim_line_end.y,   dim.dim_line_end.z);
        }
        glEnd();
        glLineWidth(1.0f);
    }
    if (!obra.cimentacion().limites.empty()) {
        glLineWidth(2.4f);
        glColor3f(0.95f, 0.35f, 0.15f);
        for (const auto& lim : obra.cimentacion().limites) {
            if (lim.vertices.size() < 2) continue;
            glBegin(lim.cerrado ? GL_LINE_LOOP : GL_LINE_STRIP);
            for (const auto& v : lim.vertices) {
                glVertex3d(v.x, v.y, 0.02);
            }
            glEnd();
        }
        glLineWidth(1.0f);
    }

    // 9.6 Fase 17 (A-046): Rectángulo visual 2D de Selección por Ventana (azul continuo) o Captura (verde discontinuo)
    if (ctx->app->selection_box_state().dragging) {
        const auto& sbox = ctx->app->selection_box_state();
        const double x0 = static_cast<double>(std::min(sbox.start_x, sbox.current_x));
        const double y0 = static_cast<double>(std::min(sbox.start_y, sbox.current_y));
        const double x1 = static_cast<double>(std::max(sbox.start_x, sbox.current_x));
        const double y1 = static_cast<double>(std::max(sbox.start_y, sbox.current_y));
        const bool is_window_inside = (sbox.current_x >= sbox.start_x);

        glMatrixMode(GL_PROJECTION);
        glPushMatrix();
        glLoadIdentity();
        glOrtho(0.0, static_cast<double>(width), static_cast<double>(height), 0.0, -1.0, 1.0);
        glMatrixMode(GL_MODELVIEW);
        glPushMatrix();
        glLoadIdentity();

        if (is_window_inside) {
            glColor4f(0.14f, 0.48f, 0.92f, 0.20f);
        } else {
            glColor4f(0.10f, 0.78f, 0.38f, 0.20f);
        }
        glBegin(GL_QUADS);
        glVertex2d(x0, y0);
        glVertex2d(x1, y0);
        glVertex2d(x1, y1);
        glVertex2d(x0, y1);
        glEnd();

        glLineWidth(1.8f);
        if (is_window_inside) {
            glColor4f(0.20f, 0.62f, 1.0f, 0.95f);
            glBegin(GL_LINE_LOOP);
            glVertex2d(x0, y0);
            glVertex2d(x1, y0);
            glVertex2d(x1, y1);
            glVertex2d(x0, y1);
            glEnd();
        } else {
            glColor4f(0.15f, 0.92f, 0.45f, 0.95f);
            glEnable(GL_LINE_STIPPLE);
            glLineStipple(2, 0xF0F0);
            glBegin(GL_LINE_LOOP);
            glVertex2d(x0, y0);
            glVertex2d(x1, y0);
            glVertex2d(x1, y1);
            glVertex2d(x0, y1);
            glEnd();
            glDisable(GL_LINE_STIPPLE);
        }
        glLineWidth(1.0f);

        glPopMatrix();
        glMatrixMode(GL_PROJECTION);
        glPopMatrix();
        glMatrixMode(GL_MODELVIEW);
    }

    glEnable(GL_DEPTH_TEST);

    SwapBuffers(ctx->gl_hdc);

    // 10. Fase 18 (A-049) + Fase 23 (A-064): Superposición en vivo de Etiquetas, Numeración, Referencias y Valores de Cargas 3D
    if (pref.mostrar_textos_elementos || pref.mostrar_informacion_elementos ||
        (ctx->show_loads_3d && obra.estructura().config_vis_cargas.mostrar_cargas_visibles &&
         obra.estructura().config_vis_cargas.mostrar_valores_numericos)) {
        const auto proj_labels = ctx->app->build_projected_viewport_labels(width, height);
        if (!proj_labels.empty()) {
            HGDIOBJ old_f = SelectObject(ctx->gl_hdc, ctx->font_small ? ctx->font_small : ctx->font_ui);
            SetBkMode(ctx->gl_hdc, OPAQUE);
            for (const auto& lbl : proj_labels) {
                if (lbl.screen_x < 4 || lbl.screen_x > width - 36 ||
                    lbl.screen_y < 4 || lbl.screen_y > height - 18) {
                    continue;
                }
                const COLORREF fg = RGB((lbl.color_rgb >> 16) & 0xFF,
                                        (lbl.color_rgb >> 8) & 0xFF,
                                        lbl.color_rgb & 0xFF);
                SetBkColor(ctx->gl_hdc, dark ? RGB(15, 23, 42) : RGB(248, 250, 252));
                SetTextColor(ctx->gl_hdc, dark ? RGB(226, 232, 240) : fg);
                const std::wstring wtxt = core::StringUtils::utf8_to_wide(" " + lbl.text + " ");
                TextOutW(ctx->gl_hdc, lbl.screen_x, lbl.screen_y, wtxt.c_str(), static_cast<int>(wtxt.size()));
            }
            if (old_f) SelectObject(ctx->gl_hdc, old_f);
        }
    }
}

void FillRectColor(HDC hdc, const RectPx& r, RgbColor c) {
    RECT rc{r.x, r.y, r.right(), r.bottom()};
    HBRUSH br = CreateSolidBrush(c.to_win32_colorref());
    FillRect(hdc, &rc, br);
    DeleteObject(br);
}

void DrawBorderRect(HDC hdc, const RectPx& r, RgbColor c) {
    RECT rc{r.x, r.y, r.right(), r.bottom()};
    HBRUSH br = CreateSolidBrush(c.to_win32_colorref());
    FrameRect(hdc, &rc, br);
    DeleteObject(br);
}

void DrawTextUtf8(HDC hdc, const RectPx& r, std::string_view text, RgbColor color, UINT flags = DT_LEFT | DT_VCENTER | DT_SINGLELINE, HFONT font = nullptr) {
    HGDIOBJ old_font = nullptr;
    if (font) {
        old_font = SelectObject(hdc, font);
    }
    RECT rc{r.x, r.y, r.right(), r.bottom()};
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, color.to_win32_colorref());
    const std::wstring wtext = core::StringUtils::utf8_to_wide(text);
    DrawTextW(hdc, wtext.c_str(), static_cast<int>(wtext.size()), &rc, flags | DT_NOPREFIX);
    if (old_font) {
        SelectObject(hdc, old_font);
    }
}

void DrawProceduralIcon(HDC hdc, const RectPx& icon_rc, std::uint32_t accent_rgb, std::string_view cmd_id) {
    const RgbColor col{
        static_cast<std::uint8_t>((accent_rgb >> 16) & 0xFF),
        static_cast<std::uint8_t>((accent_rgb >> 8) & 0xFF),
        static_cast<std::uint8_t>(accent_rgb & 0xFF)
    };
    FillRectColor(hdc, icon_rc, col);
    DrawBorderRect(hdc, icon_rc, {255, 255, 255});

    // Glifo interior representativo según familia del comando
    HPEN pen = CreatePen(PS_SOLID, 2, RGB(255, 255, 255));
    HGDIOBJ old_pen = SelectObject(hdc, pen);
    const int cx = icon_rc.x + icon_rc.width / 2;
    const int cy = icon_rc.y + icon_rc.height / 2;
    if (cmd_id.find("Nudo") != std::string_view::npos) {
        Ellipse(hdc, cx - 4, cy - 4, cx + 4, cy + 4);
    } else if (cmd_id.find("Barra") != std::string_view::npos || cmd_id.find("viga") != std::string_view::npos) {
        MoveToEx(hdc, icon_rc.x + 4, icon_rc.bottom() - 4, nullptr);
        LineTo(hdc, icon_rc.right() - 4, icon_rc.y + 4);
    } else if (cmd_id.find("Calculo") != std::string_view::npos || cmd_id.find("comprobar") != std::string_view::npos) {
        MoveToEx(hdc, icon_rc.x + 4, cy, nullptr);
        LineTo(hdc, cx - 1, icon_rc.bottom() - 4);
        LineTo(hdc, icon_rc.right() - 3, icon_rc.y + 4);
    } else {
        MoveToEx(hdc, icon_rc.x + 4, cy, nullptr);
        LineTo(hdc, icon_rc.right() - 4, cy);
        MoveToEx(hdc, cx, icon_rc.y + 4, nullptr);
        LineTo(hdc, cx, icon_rc.bottom() - 4);
    }
    SelectObject(hdc, old_pen);
    DeleteObject(pen);
}

void RefreshAllWindows(Win32GuiContext* ctx) {
    if (!ctx) return;
    if (ctx->hwnd_main) {
        const std::wstring wtitle = core::StringUtils::utf8_to_wide(ctx->app->window_title());
        SetWindowTextW(ctx->hwnd_main, wtitle.c_str());
        InvalidateRect(ctx->hwnd_main, nullptr, FALSE);
    }
    if (ctx->hwnd_area_dibujo) {
        const bool show_gl = ctx->app->obra().abierta() &&
                             ctx->app->active_modal_dialog() == ActiveModalDialog::None &&
                             !ctx->show_report_modal &&
                             ctx->open_dropdown == GuiDropdownId::None &&
                             !ctx->app->open_ribbon_submenu().visible &&
                             !ctx->app->context_menu_3d().visible;
        ShowWindow(ctx->hwnd_area_dibujo, show_gl ? SW_SHOW : SW_HIDE);
        if (show_gl) {
            InvalidateRect(ctx->hwnd_area_dibujo, nullptr, FALSE);
        }
    }
}

LRESULT CALLBACK CypeAreaDibujoWndProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    if (msg == WM_NCCREATE) {
        const auto* cs = reinterpret_cast<const CREATESTRUCTW*>(lparam);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        return DefWindowProcW(hwnd, msg, wparam, lparam);
    }
    auto* ctx = reinterpret_cast<Win32GuiContext*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            BeginPaint(hwnd, &ps);
            RECT rc{};
            GetClientRect(hwnd, &rc);
            RenderOpenGLViewport(ctx, rc.right - rc.left, rc.bottom - rc.top);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_LBUTTONDOWN: {
            SetFocus(hwnd);
            SetCapture(hwnd);
            const int mx = static_cast<short>(LOWORD(lparam));
            const int my = static_cast<short>(HIWORD(lparam));
            ctx->last_mouse_x = mx;
            ctx->last_mouse_y = my;
            if (ctx && ctx->app) {
                RECT rc{};
                GetClientRect(hwnd, &rc);
                const int vw = rc.right - rc.left;
                const int vh = rc.bottom - rc.top;

                // Si hay una herramienta CAD activa en el Ribbon y no se pulsa Shift/Control para navegar,
                // ejecutar la acción interactiva del receptor CAD en el punto 3D capturado
                if (!ctx->app->active_receptor_id().empty() && (wparam & (MK_SHIFT | MK_CONTROL)) == 0) {
                    ctx->app->handle_viewport_left_click(mx, my, vw, vh);
                    RefreshAllWindows(ctx);
                    ReleaseCapture();
                    return 0;
                }

                if ((wparam & MK_CONTROL) != 0) {
                    // Fase 17 (A-046): Con Ctrl + arrastre izquierdo, iniciar selección por rectángulo Ventana/Captura
                    ctx->app->begin_selection_box(mx, my);
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }

                if ((wparam & MK_SHIFT) != 0) {
                    ctx->dragging_pan = true;
                } else {
                    ctx->dragging_orbit = true;
                }
                if (const auto* av = ctx->app->mdi_manager().active_view()) {
                    ctx->app->picker().rebuild_index(ctx->app->obra(), ctx->app->build_category_filter());
                    ctx->selected_entity = ctx->app->picker().pick_entity(
                        ctx->app->obra(), mx, my, av->camera,
                        vw, vh, 14.0, ctx->app->build_category_filter());
                    if (ctx->selected_entity.has_value()) {
                        ctx->app->select_entities_in_box(
                            mx - 2.0, my - 2.0, mx + 2.0, my + 2.0,
                            vw, vh, cad::SelectionBoxMode::CrossingCapture, (wparam & MK_SHIFT) != 0);
                    }
                }
                RefreshAllWindows(ctx);
            }
            return 0;
        }
        case WM_RBUTTONDOWN: {
            SetFocus(hwnd);
            const int mx = static_cast<short>(LOWORD(lparam));
            const int my = static_cast<short>(HIWORD(lparam));
            ctx->last_mouse_x = mx;
            ctx->last_mouse_y = my;
            if (ctx && ctx->app) {
                if (!ctx->app->active_receptor_id().empty()) {
                    // En herramientas poligonales o encadenamiento continuo de barras, clic derecho cierra polígono o corta cadena
                    ctx->app->handle_viewport_right_click();
                    RefreshAllWindows(ctx);
                    return 0;
                }
                if ((wparam & MK_SHIFT) == 0) {
                    RECT rc{};
                    GetClientRect(hwnd, &rc);
                    ctx->app->open_viewport_context_menu(mx, my, rc.right - rc.left, rc.bottom - rc.top);
                    RefreshAllWindows(ctx);
                    return 0;
                }
            }
            SetCapture(hwnd);
            ctx->dragging_pan = true;
            return 0;
        }
        case WM_MBUTTONDOWN: {
            SetFocus(hwnd);
            SetCapture(hwnd);
            ctx->last_mouse_x = static_cast<short>(LOWORD(lparam));
            ctx->last_mouse_y = static_cast<short>(HIWORD(lparam));
            ctx->dragging_pan = true;
            return 0;
        }
        case WM_LBUTTONUP:
        case WM_RBUTTONUP:
        case WM_MBUTTONUP: {
            if (msg == WM_LBUTTONUP && ctx && ctx->app && ctx->app->selection_box_state().dragging) {
                RECT rc{};
                GetClientRect(hwnd, &rc);
                const int mx = static_cast<short>(LOWORD(lparam));
                const int my = static_cast<short>(HIWORD(lparam));
                ctx->app->finish_selection_box(mx, my, rc.right - rc.left, rc.bottom - rc.top, (wparam & MK_SHIFT) != 0);
                if (!ctx->app->selected_entities().empty()) {
                    ctx->selected_entity = ctx->app->selected_entities().front();
                }
                RefreshAllWindows(ctx);
            }
            ctx->dragging_orbit = false;
            ctx->dragging_pan = false;
            ReleaseCapture();
            return 0;
        }
        case WM_LBUTTONDBLCLK: {
            if (ctx && ctx->app) {
                RECT rc{};
                GetClientRect(hwnd, &rc);
                const int mx = static_cast<short>(LOWORD(lparam));
                const int my = static_cast<short>(HIWORD(lparam));
                if (ctx->app->handle_viewport_double_click(mx, my, rc.right - rc.left, rc.bottom - rc.top)) {
                    RefreshAllWindows(ctx);
                    return 0;
                }
                if (auto* av = ctx->app->mdi_manager().active_view_mut()) {
                    av->camera.zoom_extents(ctx->app->obra().bounding_box(), rc.right - rc.left, rc.bottom - rc.top);
                }
                RefreshAllWindows(ctx);
            }
            return 0;
        }
        case WM_MOUSEMOVE: {
            if (!ctx || !ctx->app) return 0;
            const int mx = static_cast<short>(LOWORD(lparam));
            const int my = static_cast<short>(HIWORD(lparam));
            const int dx = mx - ctx->last_mouse_x;
            const int dy = my - ctx->last_mouse_y;
            ctx->last_mouse_x = mx;
            ctx->last_mouse_y = my;

            RECT rc{};
            GetClientRect(hwnd, &rc);
            const int vw = rc.right - rc.left;
            const int vh = rc.bottom - rc.top;

            if (ctx->app->selection_box_state().dragging) {
                ctx->app->update_selection_box(mx, my);
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (ctx->dragging_orbit || ctx->dragging_pan) {
                if (auto* av = ctx->app->mdi_manager().active_view_mut()) {
                    if (ctx->dragging_orbit) {
                        av->camera.orbit(-dx * 0.008, dy * 0.008);
                    } else if (ctx->dragging_pan) {
                        av->camera.pan_pixels(dx, dy, vw, vh);
                    }
                }
                InvalidateRect(hwnd, nullptr, FALSE);
            } else {
                // Actualizar captura 3D (Snap), línea guía rubber-band y coordenadas (X, Y, Z) en barra de estado
                ctx->app->update_viewport_cursor(mx, my, vw, vh);
                InvalidateRect(hwnd, nullptr, FALSE);
                if (ctx->hwnd_main) {
                    const auto& lay = ctx->app->docking().layout();
                    RECT sb_rc{0, lay.barra_estado.y - 4, 4000, lay.barra_estado.bottom() + 4};
                    InvalidateRect(ctx->hwnd_main, &sb_rc, FALSE);
                }
            }
            return 0;
        }
        case WM_KEYDOWN: {
            if (ctx && ctx->app) {
                if (wparam == VK_ESCAPE) {
                    if (ctx->app->selection_box_state().dragging) {
                        ctx->app->clear_selection();
                    } else if (!ctx->app->selected_entities().empty() && ctx->app->active_receptor_id().empty()) {
                        ctx->app->clear_selection();
                        ctx->selected_entity = std::nullopt;
                    } else {
                        ctx->app->handle_viewport_right_click();
                    }
                    RefreshAllWindows(ctx);
                    return 0;
                }
                if (wparam == VK_DELETE) {
                    ctx->app->delete_selected_entities();
                    ctx->selected_entity = std::nullopt;
                    RefreshAllWindows(ctx);
                    return 0;
                }
                if (wparam == VK_RETURN) {
                    if (ctx->app->handle_global_enter_key()) {
                        RefreshAllWindows(ctx);
                        return 0;
                    }
                    // Abrir el cuadro modal de entrada exacta de coordenadas (X, Y, Z)
                    ctx->app->set_active_modal_dialog(ActiveModalDialog::CoordenadasExactas);
                    RefreshAllWindows(ctx);
                    return 0;
                }
            }
            return DefWindowProcW(hwnd, msg, wparam, lparam);
        }
        case WM_MOUSEWHEEL: {
            if (ctx && ctx->app) {
                const short delta = GET_WHEEL_DELTA_WPARAM(wparam);
                if (auto* av = ctx->app->mdi_manager().active_view_mut()) {
                    av->camera.zoom_wheel(delta > 0 ? 1.18 : (1.0 / 1.18));
                }
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        default:
            return DefWindowProcW(hwnd, msg, wparam, lparam);
    }
}

void PaintMainApplicationWindow(Win32GuiContext* ctx, HDC hdc, int win_w, int win_h) {
    if (!ctx || !ctx->app) return;
    ctx->hit_regions.clear();

    const auto& pal = ctx->app->palette().colors();
    const auto& lay = ctx->app->docking().layout();

    // 1. Barra de título principal y barra de herramientas de acceso rápido (QAT)
    FillRectColor(hdc, {0, 0, win_w, 26}, pal.app_barra_titulo);
    DrawTextUtf8(hdc, {14, 0, 560, 26}, ctx->app->window_title(), {255, 255, 255},
                 DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);

    struct QuickBtn { const char* id; const char* label; int w; };
    const QuickBtn qbtns[] = {
        {"Archivo_Nuevo",               "Nuevo...",          58},
        {"Archivo_GestionArchivos",     "Archivos .ed3",     82},
        {"BTN_FILE_SAVE_ED3",           "Guardar .ed3",      80},
        {"Edicion_Deshacer",            "Deshacer (Ctrl+Z)", 102},
        {"Edicion_Rehacer",             "Rehacer (Ctrl+Y)",  98},
        {"QAT_Welcome",                 "Bienvenida",        70},
        {"QAT_DemoNave",                "Demo Nave 3D",      84},
        {"Obra_GeneradorPorticos",      "Gen. Pórticos",     84},
        {"Obra_DatosGenerales",         "Datos Gen.",        74},
        {"Calculo_calcular",            "Calcular (F5)",     84},
        {"pilares_armaduras",           "Pilares H.A.",      78},
        {"pv_ed_editar_todos_portico",  "Vigas H.A.",        74},
        {"ued_editar",                  "Uniones 3D",        76},
        {"PO_curva_capacidad",          "Pushover N2",       80},
        {"Archivo_ExportarFichero",     "Exportar...",       74},
        {"QAT_ToggleTheme",             ctx->app->is_dark_mode() ? "Tema: Oscuro" : "Tema: Claro", 84}
    };
    int qx = std::max(320, win_w - 1400);
    for (const auto& qb : qbtns) {
        if (qx + qb.w > win_w - 6) break;
        RectPx br{qx, 3, qb.w, 20};
        const bool hov = br.contains(ctx->hover_mouse_x, ctx->hover_mouse_y);
        FillRectColor(hdc, br, hov ? RgbColor{56, 132, 208} : RgbColor{40, 96, 152});
        DrawBorderRect(hdc, br, {140, 180, 220});
        DrawTextUtf8(hdc, br, qb.label, {255, 255, 255}, DT_CENTER | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        ctx->hit_regions.push_back({br, qb.id, qb.label});
        qx += qb.w + 4;
    }

    // 2. Barra de pestañas del Ribbon (Estructura: 8 pestañas | Cimentación: 1 pestaña)
    FillRectColor(hdc, {0, 26, win_w, 25}, pal.ribbon_tab_inactiva_fondo);
    if (ctx->app->active_solapa() == model::SolapaActiva::Estructura) {
        const auto& tabs = ctx->app->ribbon().estructura_tabs();
        for (std::size_t i = 0; i < tabs.size(); ++i) {
            const bool active = (i == ctx->app->ribbon().active_estructura_tab_index());
            RectPx tr{static_cast<int>(10 + i * 96), 27, 92, 24};
            FillRectColor(hdc, tr, active ? pal.ribbon_tab_activa_fondo : pal.ribbon_tab_inactiva_fondo);
            DrawTextUtf8(hdc, tr, tabs[i].title,
                         active ? pal.ribbon_tab_activa_texto : pal.ribbon_tab_inactiva_texto,
                         DT_CENTER | DT_VCENTER | DT_SINGLELINE, active ? ctx->font_bold : ctx->font_ui);
            ctx->hit_regions.push_back({tr, "TAB_EST_" + std::to_string(i), tabs[i].title});
        }
    } else {
        RectPx tr{10, 27, 130, 24};
        FillRectColor(hdc, tr, pal.ribbon_tab_activa_fondo);
        DrawTextUtf8(hdc, tr, "Cimentación", pal.ribbon_tab_activa_texto,
                     DT_CENTER | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
    }

    const std::string unit_badge = "Unidades: " +
        std::string(units::UnitManager::system_name(ctx->app->obra().datos_generales().sistema_unidades)) +
        "  |  Herramienta: " + (ctx->app->active_receptor_id().empty() ? "Selección 3D" : ctx->app->active_receptor_id());
    DrawTextUtf8(hdc, {win_w - 460, 26, 448, 24}, unit_badge, {220, 235, 250},
                 DT_RIGHT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);

    // 3. Banda de grupos y botones del Ribbon (lay.banda_ribbon)
    FillRectColor(hdc, {0, 51, win_w, 92}, pal.ribbon_banda_fondo);
    DrawBorderRect(hdc, {0, 51, win_w, 92}, pal.ribbon_grupo_borde);

    const auto& groups = (ctx->app->active_solapa() == model::SolapaActiva::Estructura)
                             ? ctx->app->ribbon().current_estructura_tab().groups
                             : ctx->app->ribbon().cimentacion_groups();

    // Contar botones visibles en la pestaña activa para compactar el ancho de botón si hay muchos comandos
    std::size_t total_vis_btns = 0;
    for (const auto& g : groups) {
        for (const auto& it : g.items) {
            if (it.kind != RibbonButtonKind::Separador && it.kind != RibbonButtonKind::ExtensorDerecha) {
                ++total_vis_btns;
            }
        }
    }
    const int btn_w = (total_vis_btns > 24) ? std::clamp((win_w - 80) / static_cast<int>(total_vis_btns) - 2, 38, 56) : 56;
    const int btn_step = btn_w + 2;

    int gx = 8;
    for (const auto& grp : groups) {
        if (gx >= win_w - 36) break;
        const int grp_start_x = gx;
        int bx = gx + 3;

        auto render_ribbon_cmd = [&](const RibbonCommandItem& item) {
            if (item.kind == RibbonButtonKind::Separador || item.kind == RibbonButtonKind::ExtensorDerecha) {
                return;
            }
            if (bx + btn_w > win_w - 6) return;
            RectPx btn_rc{bx, 55, btn_w, 68};
            const bool is_submenu = (item.kind == RibbonButtonKind::SubmenuDesplegable ||
                                     item.kind == RibbonButtonKind::SubmenuModeless) &&
                                    !item.children.empty();
            const bool is_active = (ctx->app->active_receptor_id() == item.id) ||
                                   item.toggled ||
                                   (is_submenu && ctx->app->open_ribbon_submenu().visible &&
                                    ctx->app->open_ribbon_submenu().parent_command_id == item.id);
            const bool is_hover = btn_rc.contains(ctx->hover_mouse_x, ctx->hover_mouse_y);

            if (is_active) {
                FillRectColor(hdc, btn_rc, RgbColor{194, 222, 250});
                DrawBorderRect(hdc, btn_rc, RgbColor{36, 114, 200});
            } else if (is_hover) {
                FillRectColor(hdc, btn_rc, RgbColor{218, 232, 248});
                DrawBorderRect(hdc, btn_rc, RgbColor{120, 165, 215});
            }

            const auto& icon_desc = ctx->app->palette().imagen_carga_recurso("", item.source_tag, item.icon_resource);
            DrawProceduralIcon(hdc, {bx + (btn_w - 20) / 2, 58, 20, 20}, icon_desc.accent_rgb, item.id);
            const std::string lbl = is_submenu ? (item.label + " v") : item.label;
            DrawTextUtf8(hdc, {bx + 1, 80, btn_w - 2, 41}, lbl, pal.panel_texto_primario,
                         DT_CENTER | DT_TOP | DT_WORDBREAK, ctx->font_small);

            if (is_submenu) {
                ctx->hit_regions.push_back({btn_rc, "RIBBON_SUBMENU:" + item.id, item.label});
            } else {
                ctx->hit_regions.push_back({btn_rc, "CMD:" + item.id, item.label});
            }
            bx += btn_step;
        };

        for (const auto& item : grp.items) {
            render_ribbon_cmd(item);
        }

        const int grp_w = std::max(54, bx - grp_start_x + 2);
        RectPx grp_title_rc{grp_start_x, 125, grp_w, 16};
        FillRectColor(hdc, {grp_start_x + grp_w, 55, 1, 84}, pal.ribbon_grupo_borde);
        DrawTextUtf8(hdc, grp_title_rc, grp.title, pal.ribbon_grupo_titulo_texto,
                     DT_CENTER | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        gx = grp_start_x + grp_w + 5;
    }

    // 4. Barra Superior CAD (Capturas 3D + Modos de Renderizado y Consulta Gráfica de Resultados)
    FillRectColor(hdc, {0, 143, win_w, 37}, pal.panel_dock_fondo);
    DrawBorderRect(hdc, {0, 143, win_w, 37}, pal.panel_borde_control);

    auto& cap = ctx->app->docking().cad_captures(ctx->app->active_solapa());
    struct SnapPill { const char* id; const char* label; bool active; };
    const SnapPill snaps[] = {
        {"SNAP_EXT", "Snap Extremo", cap.extremo},
        {"SNAP_MED", "Punto Medio",  cap.punto_medio},
        {"SNAP_PER", "Perpend.",     cap.perpendicular},
        {"SNAP_INT", "Intersección", cap.interseccion},
        {"SNAP_REJ", "Rejilla",      cap.rejilla}
    };
    int sx = 10;
    for (const auto& sp : snaps) {
        RectPx pr{sx, 149, 86, 24};
        FillRectColor(hdc, pr, sp.active ? RgbColor{36, 114, 200} : pal.solapa_inferior_inactiva);
        DrawBorderRect(hdc, pr, pal.panel_borde_control);
        DrawTextUtf8(hdc, pr, sp.label, sp.active ? RgbColor{255, 255, 255} : pal.panel_texto_primario,
                     DT_CENTER | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        ctx->hit_regions.push_back({pr, sp.id, sp.label});
        sx += 90;
    }

    // Fase 14 (A-035): Cuadro interactivo rápido de Cota Z y Entrada Exacta de Coordenadas (X, Y, Z) / (@dX, dY, dZ)
    if (ctx->app->obra().abierta()) {
        const auto& dst = ctx->app->drawing_state();
        DrawTextUtf8(hdc, {sx + 4, 149, 44, 24}, "Cota Z:", pal.panel_texto_primario,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        RectPx z_rc{sx + 48, 149, 52, 24};
        const bool z_foc = (ctx->active_edit_field == GuiEditField::CadCotaTrabajoZ);
        FillRectColor(hdc, z_rc, z_foc ? RgbColor{255, 255, 235} : RgbColor{255, 255, 255});
        DrawBorderRect(hdc, z_rc, z_foc ? RgbColor{0, 120, 215} : pal.panel_borde_control);
        const std::string z_str = z_foc ? (ctx->edit_buffer + "|") : FormatDoubleCompact(dst.cota_trabajo_actual_m, 2);
        DrawTextUtf8(hdc, {z_rc.x + 4, z_rc.y, z_rc.width - 8, z_rc.height}, z_str,
                     {20, 24, 30}, DT_CENTER | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        ctx->hit_regions.push_back({z_rc, "EDIT_CAD_COTA_Z", "Cota Z de trabajo (m)"});
        sx += 106;

        DrawTextUtf8(hdc, {sx, 149, 54, 24}, "(X,Y,Z):", pal.panel_texto_primario,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        RectPx xyz_rc{sx + 54, 149, 134, 24};
        const bool xyz_foc = (ctx->active_edit_field == GuiEditField::CadQuickCoordExpr);
        FillRectColor(hdc, xyz_rc, xyz_foc ? RgbColor{255, 255, 235} : RgbColor{255, 255, 255});
        DrawBorderRect(hdc, xyz_rc, xyz_foc ? RgbColor{0, 120, 215} : pal.panel_borde_control);
        const std::string xyz_str = xyz_foc ? (ctx->edit_buffer + "|") : dst.coord_quick_expression;
        DrawTextUtf8(hdc, {xyz_rc.x + 5, xyz_rc.y, xyz_rc.width - 10, xyz_rc.height}, xyz_str,
                     {20, 24, 30}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        ctx->hit_regions.push_back({xyz_rc, "EDIT_CAD_QUICK_XYZ", "Introducir coordenadas X, Y, Z o @dX, dY, dZ"});

        RectPx apply_rc{xyz_rc.right() + 4, 149, 56, 24};
        FillRectColor(hdc, apply_rc, RgbColor{36, 114, 200});
        DrawBorderRect(hdc, apply_rc, pal.panel_borde_control);
        DrawTextUtf8(hdc, apply_rc, "Aplicar", {255, 255, 255}, DT_CENTER | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        ctx->hit_regions.push_back({apply_rc, "CAD_APPLY_QUICK_XYZ", "Insertar punto (X,Y,Z)"});

        RectPx modal_xyz_rc{apply_rc.right() + 4, 149, 64, 24};
        FillRectColor(hdc, modal_xyz_rc, RgbColor{180, 83, 9});
        DrawBorderRect(hdc, modal_xyz_rc, pal.panel_borde_control);
        DrawTextUtf8(hdc, modal_xyz_rc, "XYZ...", {255, 255, 255}, DT_CENTER | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        ctx->hit_regions.push_back({modal_xyz_rc, "CAD_OPEN_MODAL_XYZ", "Diálogo de Coordenadas Exactas (X,Y,Z)"});
        sx = modal_xyz_rc.right() + 8;
    }

    // Selector de modo de representación 3D, superposición de resultados y reproductor de animación armónica (A-048)
    struct ModePill { const char* id; const char* label; bool active; };
    const ModePill modes[] = {
        {"VIEW_WIRE",       "1: Alámbrico",     ctx->render_mode == cad::RenderRepresentationMode::AlambricoUnifilar},
        {"VIEW_HLR",        "2: Línea Oculta",  ctx->render_mode == cad::RenderRepresentationMode::LineaOcultaHlr},
        {"VIEW_SOLID",      "3: Perfil Real 3D",ctx->render_mode == cad::RenderRepresentationMode::PerfilRealExtruido3d},
        {"VIEW_DEF",        "Deformada 3D",     ctx->show_deformed_3d},
        {"ANIM_PLAY_PAUSE", ctx->app->animation_player().playing ? "|| Pausar Anim." : "▶ Animar Def.", ctx->app->animation_player().playing},
        {"ANIM_STEP",       "Paso +30°",        false},
        {"VIEW_FORCES",     "Esfuerzos My",     ctx->show_force_diagrams_3d},
        {"VIEW_UTIL",       "Aprovech. ELU %",  ctx->show_utilization_colors},
        {"VIEW_LOADS",      "Cargas 3D",        ctx->show_loads_3d},
        {"VIEW_CONN",       "Uniones/Placas 3D",ctx->show_connections_3d}
    };
    int mx_pill = std::max(sx + 16, win_w - 980);
    for (const auto& mp : modes) {
        if (mx_pill + 94 > win_w - 6) break;
        RectPx pr{mx_pill, 149, 92, 24};
        FillRectColor(hdc, pr, mp.active ? RgbColor{22, 130, 88} : pal.solapa_inferior_inactiva);
        DrawBorderRect(hdc, pr, pal.panel_borde_control);
        DrawTextUtf8(hdc, pr, mp.label, mp.active ? RgbColor{255, 255, 255} : pal.panel_texto_primario,
                     DT_CENTER | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        ctx->hit_regions.push_back({pr, mp.id, mp.label});
        mx_pill += 95;
    }

    // 5. Si no hay obra abierta, mostrar la Pantalla de Bienvenida de CYPE 3D (01_startup_welcome_screen.png)
    if (!ctx->app->obra().abierta()) {
        RectPx ws_rc{0, 180, win_w, lay.franja_selector_solapas.y - 180};
        FillRectColor(hdc, ws_rc, pal.bienvenida_fondo);

        // Cabecera superior CYPE 3D en la pantalla de bienvenida
        DrawTextUtf8(hdc, {60, 198, 420, 38}, "CYPE 3D", {255, 255, 255},
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_title_lg ? ctx->font_title_lg : ctx->font_bold);
        DrawTextUtf8(hdc, {210, 206, 620, 26},
                     "Cálculo de estructuras espaciales de barras y láminas de acero, hormigón, madera y aluminio",
                     {230, 234, 240}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);

        // Tarjeta 1: Archivo (Nuevo..., Gestión archivos, Ejemplos)
        RectPx card_arch{60, 248, 390, 310};
        FillRectColor(hdc, card_arch, pal.bienvenida_tarjeta_fondo);
        FillRectColor(hdc, {card_arch.x, card_arch.y, card_arch.width, 32}, pal.bienvenida_tarjeta_cabecera);
        DrawBorderRect(hdc, card_arch, pal.panel_borde_control);
        DrawTextUtf8(hdc, {card_arch.x + 14, card_arch.y, card_arch.width - 28, 32}, "Archivo",
                     {24, 26, 30}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);

        struct WelcomeCardBtn {
            const char* action;
            const char* title;
            const char* subtitle;
            std::uint32_t icon_rgb;
        };
        const WelcomeCardBtn arch_btns[] = {
            {"Archivo_Nuevo", "Nuevo...",         "Crear una nueva obra (.ed3) y configurar normativas y materiales", 0x1C5D99},
            {"WELCOME_OPEN",  "Gestión archivos", "Examinar y abrir un fichero de obra existente (.ed3)",             0xD97706},
            {"QAT_DemoNave",  "Ejemplos",         "Abrir obra ejemplo completa (NaveIndustrial2027.ed3)",             0x168258}
        };
        int by = card_arch.y + 48;
        for (const auto& b : arch_btns) {
            RectPx brc{card_arch.x + 18, by, card_arch.width - 36, 72};
            const bool hov = brc.contains(ctx->hover_mouse_x, ctx->hover_mouse_y);
            FillRectColor(hdc, brc, hov ? RgbColor{235, 244, 254} : RgbColor{255, 255, 255});
            DrawBorderRect(hdc, brc, hov ? RgbColor{36, 114, 200} : RgbColor{185, 190, 198});
            DrawProceduralIcon(hdc, {brc.x + 14, brc.y + 18, 36, 36}, b.icon_rgb, b.action);
            DrawTextUtf8(hdc, {brc.x + 62, brc.y + 12, brc.width - 72, 22}, b.title,
                         {20, 48, 92}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
            DrawTextUtf8(hdc, {brc.x + 62, brc.y + 34, brc.width - 72, 30}, b.subtitle,
                         {75, 85, 99}, DT_LEFT | DT_TOP | DT_WORDBREAK, ctx->font_small);
            ctx->hit_regions.push_back({brc, b.action, b.title});
            by += 82;
        }

        // Tarjeta 2: Últimos ficheros (MRU)
        RectPx card_mru{474, 248, 490, 310};
        FillRectColor(hdc, card_mru, pal.bienvenida_tarjeta_fondo);
        FillRectColor(hdc, {card_mru.x, card_mru.y, card_mru.width, 32}, pal.bienvenida_tarjeta_cabecera);
        DrawBorderRect(hdc, card_mru, pal.panel_borde_control);
        DrawTextUtf8(hdc, {card_mru.x + 14, card_mru.y, card_mru.width - 28, 32}, "Últimos ficheros",
                     {24, 26, 30}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);

        int my_mru = card_mru.y + 46;
        const auto& recents = ctx->app->welcome_screen().ultimos_ficheros();
        for (std::size_t i = 0; i < recents.size() && i < 3; ++i) {
            RectPx rrc{card_mru.x + 16, my_mru, card_mru.width - 32, 56};
            const bool hov = rrc.contains(ctx->hover_mouse_x, ctx->hover_mouse_y);
            FillRectColor(hdc, rrc, hov ? RgbColor{235, 244, 254} : RgbColor{255, 255, 255});
            DrawBorderRect(hdc, rrc, hov ? RgbColor{36, 114, 200} : RgbColor{190, 195, 204});
            DrawTextUtf8(hdc, {rrc.x + 12, rrc.y + 6, rrc.width - 24, 22}, recents[i].display_path,
                         {20, 65, 130}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
            DrawTextUtf8(hdc, {rrc.x + 12, rrc.y + 28, rrc.width - 24, 20},
                         recents[i].description.empty() ? "Obra de CYPE 3D (.ed3)" : recents[i].description,
                         {80, 90, 105}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
            ctx->hit_regions.push_back({rrc, "WELCOME_MRU_" + std::to_string(i), recents[i].display_path});
            my_mru += 64;
        }

        RectPx demo_btn{card_mru.x + 16, my_mru, card_mru.width - 32, 60};
        const bool demo_hov = demo_btn.contains(ctx->hover_mouse_x, ctx->hover_mouse_y);
        FillRectColor(hdc, demo_btn, demo_hov ? RgbColor{225, 240, 255} : RgbColor{242, 247, 253});
        DrawBorderRect(hdc, demo_btn, {36, 114, 200});
        DrawTextUtf8(hdc, {demo_btn.x + 14, demo_btn.y + 8, demo_btn.width - 28, 22},
                     "Ejemplo: NaveIndustrial2027.ed3", {20, 65, 130}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
        DrawTextUtf8(hdc, {demo_btn.x + 14, demo_btn.y + 30, demo_btn.width - 28, 22},
                     "Nave Industrial de 2 Vanos con Puente Grúa, Uniones y Cimentación",
                     {70, 80, 95}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        ctx->hit_regions.push_back({demo_btn, "QAT_DemoNave", "Abrir NaveIndustrial2027.ed3"});

        // Tarjeta 3: Ayuda
        RectPx card_help{988, 248, std::max(320, std::min(420, win_w - 1030)), 310};
        if (card_help.right() < win_w - 20) {
            FillRectColor(hdc, card_help, pal.bienvenida_tarjeta_fondo);
            FillRectColor(hdc, {card_help.x, card_help.y, card_help.width, 32}, pal.bienvenida_tarjeta_cabecera);
            DrawBorderRect(hdc, card_help, pal.panel_borde_control);
            DrawTextUtf8(hdc, {card_help.x + 14, card_help.y, card_help.width - 28, 32}, "Ayuda",
                         {24, 26, 30}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);

            int hy = card_help.y + 44;
            const auto& hlinks = ctx->app->welcome_screen().enlaces_ayuda();
            for (std::size_t i = 0; i < hlinks.size() && i < 6; ++i) {
                RectPx hrc{card_help.x + 16, hy, card_help.width - 32, 36};
                FillRectColor(hdc, hrc, {255, 255, 255});
                DrawBorderRect(hdc, hrc, {195, 200, 208});
                DrawProceduralIcon(hdc, {hrc.x + 10, hrc.y + 8, 20, 20}, 0x2563EB, hlinks[i]);
                DrawTextUtf8(hdc, {hrc.x + 40, hrc.y, hrc.width - 48, 36}, hlinks[i],
                             {30, 41, 59}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                hy += 42;
            }
        }
    } else {
        // 6. Paneles laterales acoplables pndock (visibles en Solapa Estructura)
        if (lay.left_dock_visible) {
            FillRectColor(hdc, lay.sub_dock_izquierdo, pal.panel_dock_fondo);
            DrawBorderRect(hdc, lay.sub_dock_izquierdo, pal.panel_borde_control);

            // Cabecera: Etiquetas y Categorías
            FillRectColor(hdc, {0, lay.panel_etiquetas_categorias.y, 382, 26}, pal.panel_dock_barra_titulo);
            DrawTextUtf8(hdc, {10, lay.panel_etiquetas_categorias.y, 360, 26},
                         "Etiquetas y Categorías (ed3base_pncapas_visualizacion)",
                         pal.panel_texto_primario, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);

            int cy_cat = lay.panel_etiquetas_categorias.y + 34;
            DrawTextUtf8(hdc, {12, cy_cat, 350, 20}, "Categorías estructurales (Clic para mostrar/ocultar):",
                         pal.ribbon_grupo_titulo_texto, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
            cy_cat += 24;

            const auto& cats = ctx->app->docking().panel_capas().categorias;
            for (std::size_t i = 0; i < cats.size(); ++i) {
                RectPx chk_rc{16, cy_cat, 18, 18};
                FillRectColor(hdc, chk_rc, cats[i].visible ? RgbColor{36, 114, 200} : RgbColor{200, 205, 212});
                DrawBorderRect(hdc, chk_rc, pal.panel_borde_control);
                if (cats[i].visible) {
                    DrawTextUtf8(hdc, chk_rc, "✓", {255, 255, 255}, DT_CENTER | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
                }
                RectPx row_rc{16, cy_cat - 2, 340, 22};
                DrawTextUtf8(hdc, {42, cy_cat - 2, 310, 22}, cats[i].nombre, pal.panel_texto_primario,
                             DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                ctx->hit_regions.push_back({row_rc, "CAT_VIS_" + std::to_string(i), cats[i].nombre});
                cy_cat += 25;
            }

            // Cabecera: Opciones de visualización e Inspector Estructural
            const int pref_y = cy_cat + 10;
            FillRectColor(hdc, {0, pref_y, 382, 26}, pal.panel_dock_barra_titulo);
            DrawTextUtf8(hdc, {10, pref_y, 360, 26},
                         "Opciones de visualización y Resumen de Cálculo",
                         pal.panel_texto_primario, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);

            int py_opt = pref_y + 32;
            const auto& pref = ctx->app->docking().panel_preferencias();
            struct PrefItem { const char* id; const char* label; bool val; };
            const PrefItem pitems[] = {
                {"PREF_EJES",   "Mostrar ejes locales de barras y láminas", pref.mostrar_ejes_locales},
                {"PREF_LAM",    "Dibujar láminas y paños con relleno",       pref.dibujar_laminas_con_relleno},
                {"PREF_CARGAS", "Dibujar diagramas con relleno translúcido", pref.dibujar_cargas_con_relleno}
            };
            for (const auto& pi : pitems) {
                RectPx chk{16, py_opt, 18, 18};
                FillRectColor(hdc, chk, pi.val ? RgbColor{36, 114, 200} : RgbColor{200, 205, 212});
                DrawBorderRect(hdc, chk, pal.panel_borde_control);
                if (pi.val) {
                    DrawTextUtf8(hdc, chk, "✓", {255, 255, 255}, DT_CENTER | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
                }
                RectPx row{16, py_opt - 2, 350, 22};
                DrawTextUtf8(hdc, {42, py_opt - 2, 325, 22}, pi.label, pal.panel_texto_primario,
                             DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                ctx->hit_regions.push_back({row, pi.id, pi.label});
                py_opt += 25;
            }

            // Tarjeta de Resumen de Cálculo e Inspector de Entidad Seleccionada
            py_opt += 8;
            RectPx sum_card{10, py_opt, 362, std::max(120, lay.sub_dock_izquierdo.bottom() - py_opt - 8)};
            FillRectColor(hdc, sum_card, ctx->app->is_dark_mode() ? RgbColor{30, 41, 59} : RgbColor{255, 255, 255});
            DrawBorderRect(hdc, sum_card, pal.panel_borde_control);

            const auto& ob = ctx->app->obra();
            const auto& ss = ctx->app->last_solver_summary();
            const auto& ds = ctx->app->last_design_summary();
            const auto& fm = ctx->app->last_foundation_model();

            int sy = py_opt + 8;
            auto draw_kv = [&](std::string_view k, std::string_view v, bool bold_val = false) {
                if (sy + 18 > sum_card.bottom()) return;
                DrawTextUtf8(hdc, {20, sy, 195, 18}, k, pal.ribbon_grupo_titulo_texto, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
                DrawTextUtf8(hdc, {215, sy, 148, 18}, v, pal.panel_texto_primario, DT_RIGHT | DT_VCENTER | DT_SINGLELINE, bold_val ? ctx->font_bold : ctx->font_small);
                sy += 19;
            };

            draw_kv("Obra activa (.ed3):", ob.datos_generales().clave, true);
            draw_kv("Nudos / Barras / Láminas:",
                    std::to_string(ob.estructura().nudos.size()) + " / " +
                    std::to_string(ob.estructura().barras.size()) + " / " +
                    std::to_string(ob.estructura().laminas.size()));
            draw_kv("GDL / Desplazamiento máx:",
                    std::to_string(ss.dof_count) + " GDL / " +
                    std::to_string(core::round_decimals(ss.max_displacement_m * 1000.0, 2)) + " mm");
            draw_kv("Comprobación ELU/ELS:",
                    std::to_string(ds.barras_que_cumplen) + "/" +
                    std::to_string(ds.comprobaciones_barras.size()) + " cumplen", true);
            draw_kv("Aprovechamiento ELU máx:",
                    std::to_string(core::round_decimals(ds.aprovechamiento_maximo_obra_pct, 1)) + " %", true);
            draw_kv("Uniones / Placas anclaje:",
                    std::to_string(ctx->app->last_connections().size()) + " / " +
                    std::to_string(ctx->app->last_baseplates().size()));
            draw_kv("Zapatas / Vigas de atado:",
                    std::to_string(fm.zapatas.size()) + " / " + std::to_string(fm.vigas.size()));

            if (ctx->selected_entity.has_value()) {
                sy += 6;
                DrawTextUtf8(hdc, {20, sy, 340, 18}, "--- Elemento Seleccionado en Vista 3D ---",
                             RgbColor{36, 114, 200}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
                sy += 20;
                if (ctx->selected_entity->kind == cad::EntityKind::Barra) {
                    if (const auto* b = ob.find_barra(ctx->selected_entity->entity_id)) {
                        draw_kv("Barra ID / Perfil:", "B" + std::to_string(b->id) + " (" + b->perfil + ")", true);
                        draw_kv("Material / Longitud:", b->material + " / " + std::to_string(core::round_decimals(ob.longitud_barra_m(b->id), 2)) + " m");
                        for (const auto& cb : ds.comprobaciones_barras) {
                            if (cb.barra_id == b->id) {
                                draw_kv("Aprovechamiento ELU:",
                                        std::to_string(core::round_decimals(cb.aprovechamiento_elu_max_pct, 1)) + " % (" +
                                        (cb.cumple_global ? "CUMPLE" : "NO CUMPLE") + ")", true);
                                break;
                            }
                        }
                    }
                } else if (ctx->selected_entity->kind == cad::EntityKind::Nudo) {
                    if (const auto* n = ob.find_nudo(ctx->selected_entity->entity_id)) {
                        draw_kv("Nudo ID:", "N" + std::to_string(n->id), true);
                        draw_kv("Coordenadas (X,Y,Z):",
                                "(" + std::to_string(core::round_decimals(n->pos.x, 1)) + ", " +
                                std::to_string(core::round_decimals(n->pos.y, 1)) + ", " +
                                std::to_string(core::round_decimals(n->pos.z, 1)) + ") m");
                    }
                }
            }
        }

        // 7. Barra de herramientas vertical 3D izquierda del área de dibujo (lay.barra_vertical_vista_3d)
        const int vx = lay.cype_mdi_frame.x;
        const int vy = lay.cype_area_dibujo.y;
        FillRectColor(hdc, {vx, vy, 24, lay.cype_area_dibujo.height}, pal.panel_dock_barra_titulo);
        struct VTool { const char* id; const char* label; };
        const VTool vtools[] = {
            {"CAM_ISO", "3D"},
            {"CAM_XY",  "XY"},
            {"CAM_XZ",  "XZ"},
            {"CAM_YZ",  "YZ"},
            {"CAM_EXT", "FIT"},
            {"CAM_ZIN", "+"},
            {"CAM_ZOUT","-"},
            {"CAM_PERSP","P"}
        };
        for (int i = 0; i < 8; ++i) {
            RectPx vrc{vx + 1, vy + 4 + i * 28, 22, 24};
            FillRectColor(hdc, vrc, pal.ribbon_banda_fondo);
            DrawBorderRect(hdc, vrc, pal.panel_borde_control);
            DrawTextUtf8(hdc, vrc, vtools[i].label, pal.panel_texto_primario,
                         DT_CENTER | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
            ctx->hit_regions.push_back({vrc, vtools[i].id, vtools[i].label});
        }

        // Cabecera del marco MDI sobre el viewport OpenGL
        FillRectColor(hdc, {lay.cype_mdi_frame.x, lay.cype_mdi_frame.y, lay.cype_mdi_frame.width, 20}, pal.panel_dock_barra_titulo);
        const std::string mdi_caption = (ctx->app->active_solapa() == model::SolapaActiva::Estructura)
            ? "Vista 3D Interactiva — Estructura [METAL3D_ESTRUCTURA] (Arrastrar: Orbitar | Clic Der.: Menú Contextual | Rueda: Zoom | Clic: Seleccionar)"
            : "Vista 3D Interactiva — Cimentación [ID_CIMENTACION] (Zapatas H.A., Vigas de Atado y Armaduras 3D)";
        DrawTextUtf8(hdc, {lay.cype_mdi_frame.x + 8, lay.cype_mdi_frame.y, lay.cype_mdi_frame.width - 16, 20},
                     mdi_caption, pal.panel_texto_primario, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);

        // Fase 15 (A-041): Banda flotante / tooltip de Lectura Puntual de Esfuerzos y Desplazamientos sobre Barras (`mar3dbarra_esfuerzos_en_posicion`)
        if (ctx->app->last_bar_cursor_reading().has_value() &&
            !ctx->app->bar_cursor_tooltip_text().empty() &&
            (ctx->app->cursor_lectura_barra_activo() || !ctx->app->last_bar_diagrams().empty())) {
            RectPx tip_rc{
                lay.cype_mdi_frame.x + 30,
                lay.cype_mdi_frame.y + 1,
                std::min(920, lay.cype_mdi_frame.width - 36),
                18
            };
            FillRectColor(hdc, tip_rc, {15, 23, 42});
            DrawBorderRect(hdc, tip_rc, {56, 189, 248});
            DrawTextUtf8(hdc, {tip_rc.x + 8, tip_rc.y, tip_rc.width - 16, tip_rc.height},
                         "Cursor Barra 3D [mar3dbarra]: " + ctx->app->bar_cursor_tooltip_text(),
                         {224, 242, 254}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        }
    }

    // 8. Diálogos Modales Interactivos de CYPE 3D
    auto draw_cype_title_bar = [&](const RectPx& mrc, std::string_view title, std::string_view close_act = "MODAL_CANCEL") {
        FillRectColor(hdc, {mrc.x, mrc.y, mrc.width, 28}, pal.dialogo_barra_titulo_roja);
        DrawProceduralIcon(hdc, {mrc.x + 6, mrc.y + 5, 18, 18}, 0x2563EB, "CYPE3D");
        DrawTextUtf8(hdc, {mrc.x + 30, mrc.y, mrc.width - 70, 28}, title, {255, 255, 255},
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
        RectPx x_rc{mrc.right() - 32, mrc.y + 3, 26, 22};
        const bool x_hov = x_rc.contains(ctx->hover_mouse_x, ctx->hover_mouse_y);
        FillRectColor(hdc, x_rc, x_hov ? RgbColor{220, 38, 38} : pal.dialogo_barra_titulo_roja);
        DrawTextUtf8(hdc, x_rc, "X", {255, 255, 255}, DT_CENTER | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
        ctx->hit_regions.push_back({x_rc, std::string(close_act), "Cerrar"});
    };

    auto draw_cype_group_box = [&](const RectPx& grc, std::string_view caption) {
        DrawBorderRect(hdc, {grc.x, grc.y + 7, grc.width, grc.height - 7}, {200, 204, 210});
        if (!caption.empty()) {
            const int cap_w = std::min(grc.width - 16, static_cast<int>(caption.size() * 7 + 12));
            FillRectColor(hdc, {grc.x + 8, grc.y, cap_w, 16}, {240, 240, 240});
            DrawTextUtf8(hdc, {grc.x + 12, grc.y - 1, cap_w - 4, 16}, caption, {25, 28, 34},
                         DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        }
    };

    auto draw_cype_button = [&](const RectPx& brc, std::string_view label, std::string_view act_id, bool primary = false) {
        const bool hov = brc.contains(ctx->hover_mouse_x, ctx->hover_mouse_y);
        RgbColor bg = primary ? (hov ? RgbColor{215, 234, 254} : RgbColor{225, 232, 242})
                              : (hov ? RgbColor{226, 236, 248} : RgbColor{225, 225, 225});
        FillRectColor(hdc, brc, bg);
        DrawBorderRect(hdc, brc, (hov || primary) ? RgbColor{0, 120, 215} : RgbColor{166, 166, 166});
        DrawTextUtf8(hdc, brc, label, {20, 22, 26}, DT_CENTER | DT_VCENTER | DT_SINGLELINE,
                     primary ? ctx->font_bold : ctx->font_ui);
        ctx->hit_regions.push_back({brc, std::string(act_id), std::string(label)});
    };

    auto draw_cype_checkbox = [&](const RectPx& row_rc, bool checked, std::string_view label, std::string_view act_id) {
        RectPx box{row_rc.x, row_rc.y + (row_rc.height - 14) / 2, 14, 14};
        FillRectColor(hdc, box, {255, 255, 255});
        DrawBorderRect(hdc, box, {110, 115, 124});
        if (checked) {
            FillRectColor(hdc, {box.x + 2, box.y + 2, 10, 10}, {0, 102, 204});
            DrawTextUtf8(hdc, {box.x - 1, box.y - 2, 16, 16}, "✓", {255, 255, 255},
                         DT_CENTER | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        }
        DrawTextUtf8(hdc, {row_rc.x + 20, row_rc.y, row_rc.width - 20, row_rc.height}, label,
                     {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        ctx->hit_regions.push_back({row_rc, std::string(act_id), std::string(label)});
    };

    auto draw_cype_radio = [&](const RectPx& row_rc, bool selected, std::string_view label, std::string_view act_id) {
        RectPx box{row_rc.x, row_rc.y + (row_rc.height - 14) / 2, 14, 14};
        FillRectColor(hdc, box, {255, 255, 255});
        DrawBorderRect(hdc, box, selected ? RgbColor{0, 102, 204} : RgbColor{115, 120, 128});
        if (selected) {
            FillRectColor(hdc, {box.x + 3, box.y + 3, 8, 8}, {0, 102, 204});
        }
        DrawTextUtf8(hdc, {row_rc.x + 22, row_rc.y, row_rc.width - 22, row_rc.height}, label,
                     {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, selected ? ctx->font_bold : ctx->font_ui);
        ctx->hit_regions.push_back({row_rc, std::string(act_id), std::string(label)});
    };

    auto draw_cype_edit_box = [&](const RectPx& erc, GuiEditField field, std::string_view current_val, std::string_view act_id, bool multiline = false) {
        const bool focused = (ctx->active_edit_field == field);
        FillRectColor(hdc, erc, focused ? RgbColor{255, 255, 242} : RgbColor{255, 255, 255});
        DrawBorderRect(hdc, erc, focused ? RgbColor{0, 120, 215} : RgbColor{140, 145, 152});
        std::string shown = focused ? (ctx->edit_buffer + "|") : std::string(current_val);
        UINT flags = multiline ? (DT_LEFT | DT_TOP | DT_WORDBREAK) : (DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        DrawTextUtf8(hdc, {erc.x + 5, erc.y + (multiline ? 4 : 0), erc.width - 10, erc.height - (multiline ? 6 : 0)},
                     shown, {15, 18, 24}, flags, ctx->font_ui);
        ctx->hit_regions.push_back({erc, std::string(act_id), std::string(current_val)});
    };

    auto draw_cype_combo = [&](const RectPx& crc, GuiDropdownId dd_id, std::string_view current_val, std::string_view act_id) {
        const bool is_open = (ctx->open_dropdown == dd_id);
        const bool hov = crc.contains(ctx->hover_mouse_x, ctx->hover_mouse_y);
        FillRectColor(hdc, crc, (is_open || hov) ? RgbColor{229, 241, 251} : RgbColor{232, 232, 232});
        DrawBorderRect(hdc, crc, (is_open || hov) ? RgbColor{0, 120, 215} : RgbColor{166, 166, 166});
        DrawTextUtf8(hdc, {crc.x + 6, crc.y, crc.width - 22, crc.height}, current_val,
                     {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        DrawTextUtf8(hdc, {crc.right() - 18, crc.y, 16, crc.height}, "v",
                     {60, 64, 72}, DT_CENTER | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        ctx->hit_regions.push_back({crc, std::string(act_id), std::string(current_val)});
    };

    if (ctx->show_report_modal) {
        const int mw = 820;
        const int mh = 540;
        const int mx = std::max(40, (win_w - mw) / 2);
        const int my = std::max(50, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, ctx->report_modal_title);
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        RectPx body_rc{mx + 14, my + 38, mw - 28, mh - 86};
        FillRectColor(hdc, body_rc, {255, 255, 255});
        DrawBorderRect(hdc, body_rc, {180, 185, 192});
        DrawTextUtf8(hdc, {body_rc.x + 10, body_rc.y + 8, body_rc.width - 20, body_rc.height - 16},
                     ctx->report_modal_body, {24, 28, 34}, DT_LEFT | DT_TOP | DT_WORDBREAK, ctx->font_mono);
        draw_cype_button({mx + mw - 116, my + mh - 38, 102, 26}, "Cerrar", "MODAL_CANCEL", true);
    } else if (ctx->app->active_modal_dialog() == ActiveModalDialog::NuevaObraClave) {
        // DIÁLOGO 1: Nueva obra (02_dialog_nueva_obra.png) — 535 x 297
        const int mw = 540;
        const int mh = 304;
        const int mx = std::max(40, (win_w - mw) / 2);
        const int my = std::max(60, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, "Nueva obra");
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        const auto& dlg = ctx->app->dlg_nueva_obra();
        RectPx grp{mx + 8, my + 34, mw - 16, mh - 78};
        DrawBorderRect(hdc, grp, {205, 208, 214});

        DrawTextUtf8(hdc, {grp.x + 10, grp.y + 12, 130, 22}, "Directorio:", {20, 22, 26},
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp.x + 145, grp.y + 12, 268, 22}, GuiEditField::NuevaObraDirectorio,
                           dlg.directorio(), "EDIT_NO_DIR");
        draw_cype_button({grp.x + 420, grp.y + 11, 92, 24}, "Examinar", "BTN_NO_BROWSE");

        DrawTextUtf8(hdc, {grp.x + 10, grp.y + 44, 130, 22}, "Nombre del fichero:", {20, 22, 26},
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp.x + 145, grp.y + 44, 210, 22}, GuiEditField::NuevaObraClave,
                           dlg.nombre_fichero(), "EDIT_NO_CLAVE");
        DrawTextUtf8(hdc, {grp.x + 362, grp.y + 44, 140, 22}, ".ed3  (Haz clic para editar)", {70, 75, 84},
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);

        DrawTextUtf8(hdc, {grp.x + 10, grp.y + 76, 130, 22}, "Descripción:", {20, 22, 26},
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp.x + 10, grp.y + 100, grp.width - 20, 110}, GuiEditField::NuevaObraDescripcion,
                           dlg.descripcion(), "EDIT_NO_DESC", true);

        draw_cype_button({mx + mw - 196, my + mh - 34, 88, 24}, "Aceptar", "MODAL_OK", true);
        draw_cype_button({mx + mw - 98, my + mh - 34, 88, 24}, "Cancelar", "MODAL_CANCEL");
    } else if (ctx->app->active_modal_dialog() == ActiveModalDialog::AsistenteNuevaObra) {
        // DIÁLOGO 2: Asistente Nueva obra (03_dialog_wizard_nueva_obra.png) — 640 x 478
        const int mw = 650;
        const int mh = 480;
        const int mx = std::max(40, (win_w - mw) / 2);
        const int my = std::max(60, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, "Nueva obra");
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        const auto& wiz = ctx->app->wizard_nueva_obra();
        const auto modo = wiz.modo_seleccionado();

        // Panel izquierdo con radio buttons y descripción detallada
        RectPx left_rc{mx + 10, my + 36, 405, mh - 82};
        DrawBorderRect(hdc, left_rc, {205, 208, 214});

        draw_cype_radio({left_rc.x + 12, left_rc.y + 14, left_rc.width - 24, 24},
                        modo == ModoCreacionNuevaObra::ObraVacia,
                        "Obra vacía", "WIZ_MODE_VACIA");
        draw_cype_radio({left_rc.x + 12, left_rc.y + 44, left_rc.width - 24, 24},
                        modo == ModoCreacionNuevaObra::IntroduccionAutomaticaIFC,
                        "Introducción automática IFC", "WIZ_MODE_IFC");
        draw_cype_radio({left_rc.x + 12, left_rc.y + 74, left_rc.width - 24, 24},
                        modo == ModoCreacionNuevaObra::ImportacionDxfDwgTxt,
                        "Importación de ficheros de texto y de ficheros DXF o DWG", "WIZ_MODE_DXF");
        draw_cype_radio({left_rc.x + 12, left_rc.y + 104, left_rc.width - 24, 24},
                        modo == ModoCreacionNuevaObra::GeneradorPorticos,
                        "Generador de Pórticos integrado", "WIZ_MODE_PORTICOS");

        FillRectColor(hdc, {left_rc.x + 8, left_rc.y + 140, left_rc.width - 16, 1}, {205, 208, 214});

        std::string mode_desc;
        if (modo == ModoCreacionNuevaObra::ObraVacia) {
            mode_desc = "Crea una obra nueva vacía en CYPE 3D.\r\n\r\n"
                        "Al pulsar Aceptar se abrirá automáticamente el diálogo modal de Datos generales "
                        "(Normas, Acero laminado y conformado, Hormigón, Madera, Aluminio, Acciones sísmicas, "
                        "Resistencia al fuego, Estados límite y Terreno de cimentación).";
            DrawTextUtf8(hdc, {left_rc.x + 14, left_rc.y + 154, left_rc.width - 28, left_rc.height - 164},
                         mode_desc, {35, 40, 48}, DT_LEFT | DT_TOP | DT_WORDBREAK, ctx->font_ui);
        } else if (modo == ModoCreacionNuevaObra::IntroduccionAutomaticaIFC ||
                   modo == ModoCreacionNuevaObra::ImportacionDxfDwgTxt) {
            const bool is_ifc = (modo == ModoCreacionNuevaObra::IntroduccionAutomaticaIFC);
            mode_desc = is_ifc
                ? "Genera automáticamente la estructura a partir de un modelo BIM en formato IFC (IFCCOLUMN, IFCBEAM, IFCCARTESIANPOINT)."
                : "Genera una estructura espacial de nudos y barras a partir de las líneas de ficheros DXF, DWG o de texto (.txt).";
            DrawTextUtf8(hdc, {left_rc.x + 14, left_rc.y + 148, left_rc.width - 28, 42},
                         mode_desc, {35, 40, 48}, DT_LEFT | DT_TOP | DT_WORDBREAK, ctx->font_small);

            // Fase 14 (A-038): Controles interactivos de selección de fichero DXF/TXT o IFC + Examinar...
            DrawTextUtf8(hdc, {left_rc.x + 14, left_rc.y + 194, 240, 20},
                         is_ifc ? "Fichero BIM IFC (*.ifc):" : "Fichero CAD / Texto (*.dxf;*.txt):",
                         {20, 48, 92}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
            draw_cype_edit_box({left_rc.x + 14, left_rc.y + 216, left_rc.width - 118, 22},
                               GuiEditField::WizardImportPath, wiz.ruta_fichero_importacion(), "EDIT_WIZ_IMP_PATH");
            draw_cype_button({left_rc.right() - 98, left_rc.y + 215, 84, 24}, "Examinar...", "BTN_WIZ_BROWSE_IMPORT");

            DrawTextUtf8(hdc, {left_rc.x + 14, left_rc.y + 248, 110, 20}, "Perfil por defecto:", {20, 22, 26},
                         DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
            draw_cype_edit_box({left_rc.x + 126, left_rc.y + 248, 96, 20},
                               GuiEditField::WizardImportPerfil, wiz.perfil_importacion_defecto(), "EDIT_WIZ_IMP_PERFIL");
            DrawTextUtf8(hdc, {left_rc.x + 232, left_rc.y + 248, 60, 20}, "Material:", {20, 22, 26},
                         DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
            draw_cype_edit_box({left_rc.x + 294, left_rc.y + 248, 86, 20},
                               GuiEditField::WizardImportMaterial, wiz.material_importacion_defecto(), "EDIT_WIZ_IMP_MAT");

            draw_cype_button({left_rc.x + 14, left_rc.y + 278, 205, 24},
                             is_ifc ? "Asistente de importación IFC..." : "Asistente de importación DXF/TXT...",
                             "WIZ_OPEN_IMPORT_DIALOG");

            const std::string hint = wiz.ruta_fichero_importacion().empty()
                ? "(Si deja la ruta vacía se cargará la estructura de demostración por defecto)"
                : ("Fichero seleccionado: " + wiz.ruta_fichero_importacion());
            DrawTextUtf8(hdc, {left_rc.x + 14, left_rc.y + 308, left_rc.width - 28, 36},
                         hint, {80, 88, 100}, DT_LEFT | DT_TOP | DT_WORDBREAK, ctx->font_small);
        } else {
            mode_desc = "Crea la geometría, correas y cargas climáticas de nieve y viento de una nave industrial de pórticos "
                        "y la exporta directamente a CYPE 3D.\r\n\r\n"
                        "Al pulsar Aceptar (o el botón inferior) se abrirá el diálogo interactivo del Generador de Pórticos.";
            DrawTextUtf8(hdc, {left_rc.x + 14, left_rc.y + 150, left_rc.width - 28, 110},
                         mode_desc, {35, 40, 48}, DT_LEFT | DT_TOP | DT_WORDBREAK, ctx->font_ui);
            draw_cype_button({left_rc.x + 14, left_rc.y + 270, 240, 26},
                             "Configurar Generador de Pórticos...", "WIZ_OPEN_GENPORT_DIALOG", true);
        }

        // Panel derecho con previsualización alámbrica 3D (CypeAreaDibujo)
        RectPx prev_rc{mx + 423, my + 36, 216, 165};
        FillRectColor(hdc, prev_rc, {191, 191, 191});
        DrawBorderRect(hdc, prev_rc, {150, 154, 162});

        HPEN pen_wire = CreatePen(PS_SOLID, 1, RGB(0, 110, 110));
        HGDIOBJ old_pen = SelectObject(hdc, pen_wire);
        for (const auto& seg : wiz.preview_wireframe_3d()) {
            auto project_pt = [&](const core::Vec3d& p) -> POINT {
                const double ix = (p.x - p.y * 0.55) * 9.5;
                const double iy = (p.x * 0.30 + p.y * 0.35 - p.z * 1.15) * 9.5;
                return POINT{
                    static_cast<LONG>(prev_rc.x + 58 + ix),
                    static_cast<LONG>(prev_rc.y + 122 + iy)
                };
            };
            const POINT p0 = project_pt(seg.a);
            const POINT p1 = project_pt(seg.b);
            MoveToEx(hdc, p0.x, p0.y, nullptr);
            LineTo(hdc, p1.x, p1.y);
        }
        SelectObject(hdc, old_pen);
        DeleteObject(pen_wire);

        draw_cype_button({mx + mw - 294, my + mh - 36, 88, 24}, "Aceptar", "MODAL_OK", true);
        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "< Anterior", "MODAL_BACK");
        draw_cype_button({mx + mw - 98,  my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    } else if (ctx->app->active_modal_dialog() == ActiveModalDialog::DatosGenerales) {
        // DIÁLOGO 3: Datos generales / Obra vacía (04_dialog_step4.png & 14_dialog_datos_generales.png) — 848 x 774
        const int mw = 848;
        const int mh = std::min(774, win_h - 36);
        const int mx = std::max(20, (win_w - mw) / 2);
        const int my = std::max(18, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});

        auto& dlg = ctx->app->dlg_datos_generales();
        auto& dg = dlg.draft_mut();
        const std::string dlg_title = dlg.modo_asistente_inicial()
            ? (dg.descripcion.empty() ? "Obra vacía" : dg.descripcion)
            : "Datos generales";
        draw_cype_title_bar(mrc, dlg_title);
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        // Si no estamos en modo asistente, mostrar Clave y Descripción editables arriba (14_dialog_datos_generales.png)
        int top_y = my + 34;
        if (!dlg.modo_asistente_inicial()) {
            RectPx clave_grp{mx + 10, top_y, mw - 20, 32};
            DrawBorderRect(hdc, clave_grp, {200, 204, 210});
            DrawTextUtf8(hdc, {clave_grp.x + 10, clave_grp.y + 5, 50, 22}, "Clave:", {20, 22, 26},
                         DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
            DrawTextUtf8(hdc, {clave_grp.x + 60, clave_grp.y + 5, 160, 22}, dg.clave, {15, 55, 120},
                         DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
            DrawTextUtf8(hdc, {clave_grp.x + 235, clave_grp.y + 5, 85, 22}, "Descripción:", {20, 22, 26},
                         DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
            draw_cype_edit_box({clave_grp.x + 322, clave_grp.y + 5, clave_grp.width - 332, 22},
                               GuiEditField::DatosGenDescrObra, dg.descripcion, "EDIT_DG_DESC");
            top_y += 36;
        }

        // 3.1 Franja superior de Normas (04_dialog_step4.png)
        RectPx normas_grp{mx + 10, top_y, mw - 20, 56};
        DrawBorderRect(hdc, normas_grp, {200, 204, 210});
        DrawTextUtf8(hdc, {normas_grp.x + 10, normas_grp.y + 16, 62, 22}, "Normas:", {20, 22, 26},
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);

        RectPx normas_box{normas_grp.x + 76, normas_grp.y + 6, normas_grp.width - 144, 44};
        FillRectColor(hdc, normas_box, {247, 248, 250});
        DrawBorderRect(hdc, normas_box, {195, 198, 205});
        const std::string normas_line1 =
            "Hormigón: " + dg.norma_hormigon +
            "    |    Aceros conformados: " + dg.norma_acero_conformado +
            "    |    Aceros laminados y armados: " + dg.norma_acero_laminado;
        const std::string normas_line2 =
            "Madera: " + dg.norma_madera +
            "    |    Aluminio Extruido: " + dg.norma_aluminio +
            "    |    Sismo: " + dg.norma_sismo;
        DrawTextUtf8(hdc, {normas_box.x + 8, normas_box.y + 4, normas_box.width - 16, 18}, normas_line1,
                     {25, 30, 38}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        DrawTextUtf8(hdc, {normas_box.x + 8, normas_box.y + 22, normas_box.width - 16, 18}, normas_line2,
                     {25, 30, 38}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        ctx->hit_regions.push_back({normas_box, "DG_SUB_NORMAS", "Configurar Normas"});

        RectPx btn_normas{normas_grp.right() - 58, normas_grp.y + 8, 48, 40};
        draw_cype_button(btn_normas, "", "DG_SUB_NORMAS");
        DrawProceduralIcon(hdc, {btn_normas.x + 12, btn_normas.y + 8, 24, 24}, 0xB45309, "Normas");

        const int col_y = top_y + 62;
        const int left_x = mx + 10;
        const int left_w = 342;
        const int right_x = mx + 360;
        const int right_w = mw - 370;

        // 3.2 Columna Izquierda: Grupo Perfiles (Acero laminado, Acero conformado, Hormigón, Madera, Aluminio)
        RectPx grp_perfiles{left_x, col_y, left_w, 168};
        draw_cype_group_box(grp_perfiles, "Perfiles");

        DrawTextUtf8(hdc, {left_x + 12, col_y + 22, 118, 22}, "Acero laminado:", {20, 22, 26},
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_combo({left_x + 132, col_y + 22, 164, 22}, GuiDropdownId::AceroLaminado,
                        dg.acero_laminado, "DD_OPEN_ACERO_LAM");
        draw_cype_button({left_x + 302, col_y + 22, 28, 22}, "fy", "DG_INFO_FY_LAM");

        DrawTextUtf8(hdc, {left_x + 12, col_y + 50, 118, 22}, "Acero conformado:", {20, 22, 26},
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_combo({left_x + 132, col_y + 50, 164, 22}, GuiDropdownId::AceroConformado,
                        dg.acero_conformado, "DD_OPEN_ACERO_CONF");
        draw_cype_button({left_x + 302, col_y + 50, 28, 22}, "fy", "DG_INFO_FY_CONF");

        DrawTextUtf8(hdc, {left_x + 12, col_y + 78, 118, 22}, "Hormigón:", {20, 22, 26},
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_combo({left_x + 132, col_y + 78, 198, 22}, GuiDropdownId::HormigonPerfil,
                        dg.hormigon_estructural, "DD_OPEN_HORM_PERFIL");

        // Botones Madera y Aluminio con icono y valor actual
        RectPx btn_madera{left_x + 28, col_y + 108, 132, 34};
        draw_cype_button(btn_madera, "", "DG_SUB_MADERA");
        DrawProceduralIcon(hdc, {btn_madera.x + 8, btn_madera.y + 7, 20, 20}, 0xB45309, "Madera");
        DrawTextUtf8(hdc, {btn_madera.x + 34, btn_madera.y + 2, 94, 16}, "Madera", {20, 22, 26},
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
        DrawTextUtf8(hdc, {btn_madera.x + 34, btn_madera.y + 16, 94, 14},
                     dg.madera + " (" + dg.clase_servicio_madera + ")",
                     {70, 76, 86}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);

        RectPx btn_aluminio{left_x + 180, col_y + 108, 136, 34};
        draw_cype_button(btn_aluminio, "", "DG_SUB_ALUMINIO");
        DrawProceduralIcon(hdc, {btn_aluminio.x + 8, btn_aluminio.y + 7, 20, 20}, 0x475569, "Aluminio");
        DrawTextUtf8(hdc, {btn_aluminio.x + 34, btn_aluminio.y + 2, 98, 16}, "Aluminio", {20, 22, 26},
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
        DrawTextUtf8(hdc, {btn_aluminio.x + 34, btn_aluminio.y + 16, 98, 14}, dg.aluminio,
                     {70, 76, 86}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);

        // 3.3 Columna Izquierda: Grupo Acciones
        const int acc_y = col_y + 174;
        RectPx grp_acciones{left_x, acc_y, left_w, 294};
        draw_cype_group_box(grp_acciones, "Acciones");

        draw_cype_checkbox({left_x + 16, acc_y + 22, 190, 22}, dg.con_sismo_dinamico,
                           "Con sismo dinámico", "DG_TOGGLE_SISMO");
        draw_cype_button({left_x + 216, acc_y + 20, 112, 24}, "Parámetros...", "DG_SUB_SISMO");

        struct AccRowBtn {
            const char* label;
            std::string status;
            const char* act_id;
            std::uint32_t icon_rgb;
        };
        const AccRowBtn acc_rows[] = {
            {"Resistencia al fuego",
             dg.resistencia_al_fuego_activa ? ("Activa (" + dg.clase_resistencia_fuego + ")") : "No comprobar",
             "DG_SUB_FUEGO", 0xDC2626},
            {"Estados límite (combinaciones)",
             "Criterio acero: " + dg.estados_limite.criterio_acero_laminado + " | Nieve: " + dg.estados_limite.categoria_uso_nieve,
             "DG_OPEN_ESTADOS_LIMITE", 0x1D4ED8},
            {"Hipótesis adicionales",
             std::to_string(ctx->app->obra().estructura().hipotesis.size()) + " hipótesis definidas",
             "DG_SUB_HIPOTESIS", 0x047857},
            {"Cimentación", "Acciones en apoyos", "DG_SUB_HIPOTESIS", 0x7C2D12},
            {"Proceso constructivo", "Fases de ejecución", "DG_SUB_HIPOTESIS", 0x4338CA}
        };
        int ay = acc_y + 54;
        for (const auto& ar : acc_rows) {
            DrawTextUtf8(hdc, {left_x + 16, ay + 2, 240, 20}, ar.label, {20, 22, 26},
                         DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
            DrawTextUtf8(hdc, {left_x + 16, ay + 20, 240, 16}, ar.status, {80, 86, 98},
                         DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
            RectPx brc{left_x + left_w - 64, ay + 2, 50, 34};
            draw_cype_button(brc, "", ar.act_id);
            DrawProceduralIcon(hdc, {brc.x + 15, brc.y + 7, 20, 20}, ar.icon_rgb, ar.act_id);
            ctx->hit_regions.push_back({{left_x + 14, ay, left_w - 28, 38}, ar.act_id, ar.label});
            ay += 46;
        }

        // 3.4 Columna Izquierda: Opciones y Ambiente
        const int opt_y = acc_y + 300;
        RectPx grp_opciones{left_x, opt_y, 206, 136};
        draw_cype_group_box(grp_opciones, "Opciones");
        draw_cype_button({left_x + 12,  opt_y + 26, 86, 42}, "Pilares",     "DG_SUB_OPCIONES");
        draw_cype_button({left_x + 108, opt_y + 26, 86, 42}, "Cimentación", "DG_SUB_OPCIONES");
        draw_cype_button({left_x + 12,  opt_y + 78, 86, 42}, "Vigas",       "DG_SUB_OPCIONES");
        draw_cype_button({left_x + 108, opt_y + 78, 86, 42}, "Uniones",     "DG_SUB_OPCIONES");

        RectPx grp_ambiente{left_x + 214, opt_y, 128, 136};
        draw_cype_group_box(grp_ambiente, "Ambiente");
        draw_cype_button({grp_ambiente.x + 14, opt_y + 28, 100, 56}, "Vigas", "DD_OPEN_AMBIENTE");
        DrawTextUtf8(hdc, {grp_ambiente.x + 6, opt_y + 92, 116, 34}, dg.ambiente_vigas,
                     {45, 52, 64}, DT_CENTER | DT_TOP | DT_WORDBREAK, ctx->font_small);

        // 3.5 Columna Derecha: Hormigón armado
        RectPx grp_ha{right_x, col_y, right_w, 286};
        draw_cype_group_box(grp_ha, "Hormigón armado");

        DrawTextUtf8(hdc, {right_x + 14, col_y + 24, 240, 22}, "Hormigón para pilares:", {20, 22, 26},
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_combo({right_x + 258, col_y + 24, right_w - 272, 22}, GuiDropdownId::HormigonPilares,
                        dg.hormigon_pilares, "DD_OPEN_HORM_PILARES");

        DrawTextUtf8(hdc, {right_x + 14, col_y + 52, 240, 22}, "Hormigón para vigas de forjado:", {20, 22, 26},
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_combo({right_x + 258, col_y + 52, right_w - 272, 22}, GuiDropdownId::HormigonVigas,
                        dg.hormigon_vigas, "DD_OPEN_HORM_VIGAS");

        DrawTextUtf8(hdc, {right_x + 14, col_y + 80, 240, 22}, "Hormigón para elementos de cimentación:", {20, 22, 26},
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_combo({right_x + 258, col_y + 80, right_w - 272, 22}, GuiDropdownId::HormigonCimentacion,
                        dg.hormigon_cimentacion, "DD_OPEN_HORM_CIM");

        DrawTextUtf8(hdc, {right_x + 14, col_y + 114, 150, 22}, "Acero de barras:", {20, 22, 26},
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_combo({right_x + 170, col_y + 114, 180, 22}, GuiDropdownId::AceroBarras,
                        dg.acero_barras, "DD_OPEN_ACERO_BARRAS");
        draw_cype_button({right_x + right_w - 110, col_y + 112, 96, 26}, "Detalles H.A.", "DG_SUB_HORMIGON");

        DrawTextUtf8(hdc, {right_x + 14, col_y + 148, 220, 22}, "Características del árido:", {20, 22, 26},
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_combo({right_x + 236, col_y + 148, right_w - 250, 22}, GuiDropdownId::AridoHormigon,
                        dg.caracteristicas_arido, "DD_OPEN_ARIDO");

        DrawTextUtf8(hdc, {right_x + 14, col_y + 186, 280, 22}, "Recubrimientos geométricos (cm):", {20, 22, 26},
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({right_x + right_w - 134, col_y + 186, 68, 22}, GuiEditField::HormigonRecubrimientoCm,
                           FormatDoubleCompact(dg.recubrimiento_geometrico_cm, 1), "EDIT_DG_RECUB");
        draw_cype_button({right_x + right_w - 60, col_y + 184, 46, 24}, "...", "DG_SUB_HORMIGON");

        DrawTextUtf8(hdc, {right_x + 14, col_y + 224, 280, 22}, "Mermas de acero (%):", {20, 22, 26},
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({right_x + right_w - 134, col_y + 224, 68, 22}, GuiEditField::HormigonMermaPct,
                           FormatDoubleCompact(dg.merma_acero_pct, 1), "EDIT_DG_MERMA");
        draw_cype_button({right_x + right_w - 60, col_y + 222, 46, 24}, "...", "DG_SUB_HORMIGON");

        // 3.6 Columna Derecha: Terreno de cimentación (Zapatas + pestañas Pilotes / Micropilotes)
        const int terr_y = col_y + 292;
        RectPx grp_terr{right_x, terr_y, right_w, 318};
        draw_cype_group_box(grp_terr, "Terreno de cimentación");

        draw_cype_checkbox({right_x + 14, terr_y + 20, right_w - 28, 20},
                           dg.verificar_deslizamiento_zapatas,
                           "Verificar deslizamiento de zapatas", "DG_TOGGLE_DESLIZ_ZAP");

        DrawTextUtf8(hdc, {right_x + 14, terr_y + 44, 300, 20},
                     "Tensión admisible en situaciones persistentes:", {20, 22, 26},
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({right_x + 318, terr_y + 44, 64, 20}, GuiEditField::TerrenoPersistenteMpa,
                           FormatDoubleCompact(dg.tension_terreno_persistente_mpa, 2), "EDIT_TERR_PERS");
        DrawTextUtf8(hdc, {right_x + 388, terr_y + 44, 38, 20}, "MPa", {20, 22, 26},
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_button({right_x + right_w - 44, terr_y + 42, 30, 24}, "...", "DG_CYCLE_SOIL_PRESET");

        DrawTextUtf8(hdc, {right_x + 14, terr_y + 70, 300, 20},
                     "Tensión admisible en situaciones sísmicas y accidentales:", {20, 22, 26},
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({right_x + 318, terr_y + 70, 64, 20}, GuiEditField::TerrenoAccidentalMpa,
                           FormatDoubleCompact(dg.tension_terreno_accidental_mpa, 2), "EDIT_TERR_ACC");
        DrawTextUtf8(hdc, {right_x + 388, terr_y + 70, 38, 20}, "MPa", {20, 22, 26},
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);

        // Pestañas Pilotes (Hormigón armado) / Micropilotes
        const bool tab_pilotes = (dlg.pestana_terreno_activa() == PestanaPilotesTerreno::PilotesHormigonArmado);
        RectPx tab0_rc{right_x + 10, terr_y + 100, 170, 24};
        RectPx tab1_rc{right_x + 182, terr_y + 100, 110, 24};
        FillRectColor(hdc, tab0_rc, tab_pilotes ? RgbColor{255, 255, 255} : RgbColor{225, 228, 232});
        DrawBorderRect(hdc, tab0_rc, {180, 184, 190});
        DrawTextUtf8(hdc, tab0_rc, "Pilotes (Hormigón armado)", {20, 22, 26},
                     DT_CENTER | DT_VCENTER | DT_SINGLELINE, tab_pilotes ? ctx->font_bold : ctx->font_ui);
        ctx->hit_regions.push_back({tab0_rc, "DG_TAB_PILOTES", "Pilotes"});

        FillRectColor(hdc, tab1_rc, !tab_pilotes ? RgbColor{255, 255, 255} : RgbColor{225, 228, 232});
        DrawBorderRect(hdc, tab1_rc, {180, 184, 190});
        DrawTextUtf8(hdc, tab1_rc, "Micropilotes", {20, 22, 26},
                     DT_CENTER | DT_VCENTER | DT_SINGLELINE, !tab_pilotes ? ctx->font_bold : ctx->font_ui);
        ctx->hit_regions.push_back({tab1_rc, "DG_TAB_MICROPILOTES", "Micropilotes"});

        RectPx tab_body{right_x + 10, terr_y + 123, right_w - 20, 186};
        FillRectColor(hdc, tab_body, {246, 246, 246});
        DrawBorderRect(hdc, tab_body, {190, 194, 200});

        if (tab_pilotes) {
            DrawTextUtf8(hdc, {tab_body.x + 10, tab_body.y + 12, 280, 20},
                         "Excentricidad para momento mínimo:", {20, 22, 26},
                         DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
            draw_cype_edit_box({tab_body.x + 318, tab_body.y + 12, 64, 20}, GuiEditField::PiloteRozamientoFusteKpa,
                               FormatDoubleCompact(dg.pilotes_hormigon.excentricidad_momento_minimo_m, 2), "EDIT_PIL_ROZ");
            DrawTextUtf8(hdc, {tab_body.x + 388, tab_body.y + 12, 48, 20}, "m", {20, 22, 26},
                         DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);

            DrawTextUtf8(hdc, {tab_body.x + 10, tab_body.y + 40, 304, 34},
                         "Factor de capacidad portante por fuste y punta:",
                         {20, 22, 26}, DT_LEFT | DT_TOP | DT_WORDBREAK, ctx->font_ui);
            draw_cype_edit_box({tab_body.x + 318, tab_body.y + 46, 64, 20}, GuiEditField::PiloteFraccionDiametro,
                               FormatDoubleCompact(dg.pilotes_hormigon.factor_pilotes_punta, 2), "EDIT_PIL_FRAC");

            DrawTextUtf8(hdc, {tab_body.x + 10, tab_body.y + 82, 304, 34},
                         "Coeficiente de pandeo de pilotes:",
                         {20, 22, 26}, DT_LEFT | DT_TOP | DT_WORDBREAK, ctx->font_ui);
            draw_cype_edit_box({tab_body.x + 318, tab_body.y + 88, 64, 20}, GuiEditField::PiloteLongNoColabSupM,
                               FormatDoubleCompact(dg.pilotes_hormigon.coeficiente_pandeo, 2), "EDIT_PIL_LONG");

            draw_cype_checkbox({tab_body.x + 10, tab_body.y + 126, 380, 22},
                               dg.pilotes_hormigon.considerar_esfuerzos_axil_reducido,
                               "Considerar esfuerzos con axil reducido", "DG_TOGGLE_PIL_ROZ_NEG");
            draw_cype_checkbox({tab_body.x + 10, tab_body.y + 152, 380, 22},
                               dg.pilotes_hormigon.analisis_estabilidad_lateral,
                               "Análisis de estabilidad lateral", "DG_TOGGLE_PIL_PANDEO");
        } else {
            DrawTextUtf8(hdc, {tab_body.x + 10, tab_body.y + 20, 300, 24},
                         "Excentricidad para momento mínimo en micropilotes:", {20, 22, 26},
                         DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
            draw_cype_edit_box({tab_body.x + 318, tab_body.y + 20, 64, 22}, GuiEditField::MicropiloteAdherenciaKpa,
                               FormatDoubleCompact(dg.micropilotes.excentricidad_momento_minimo_m, 2), "EDIT_MICRO_ADH");
            DrawTextUtf8(hdc, {tab_body.x + 388, tab_body.y + 20, 48, 22}, "m", {20, 22, 26},
                         DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);

            DrawTextUtf8(hdc, {tab_body.x + 10, tab_body.y + 62, 300, 24},
                         "Coeficiente de pandeo en micropilotes:", {20, 22, 26},
                         DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
            draw_cype_edit_box({tab_body.x + 318, tab_body.y + 62, 64, 22}, GuiEditField::MicropiloteLongNoColabM,
                               FormatDoubleCompact(dg.micropilotes.coeficiente_pandeo, 2), "EDIT_MICRO_LONG");
        }

        // 3.7 Botonera inferior (Modo Asistente: Cancelar, < Anterior, Siguiente >, Terminar | Modo Edición: Aceptar, Cancelar)
        const int btn_y = my + mh - 32;
        if (dlg.modo_asistente_inicial()) {
            draw_cype_button({mx + mw - 388, btn_y, 88, 24}, "Cancelar",    "MODAL_CANCEL");
            draw_cype_button({mx + mw - 292, btn_y, 88, 24}, "< Anterior",  "MODAL_BACK");
            draw_cype_button({mx + mw - 196, btn_y, 88, 24}, "Siguiente >", "DG_OPEN_ESTADOS_LIMITE");
            draw_cype_button({mx + mw - 100, btn_y, 88, 24}, "Terminar",    "MODAL_OK", true);
        } else {
            draw_cype_button({mx + mw - 196, btn_y, 88, 24}, "Aceptar",  "MODAL_OK", true);
            draw_cype_button({mx + mw - 100, btn_y, 88, 24}, "Cancelar", "MODAL_CANCEL");
        }

        // 3.8 Sub-diálogos modales emergentes sobre Datos Generales (Normas, Madera, Aluminio, Sismo, Fuego, Hormigón, Hipótesis, Opciones)
        if (dlg.submodal_activo() != SubmodalDatosGenerales::Ninguno) {
            const int smw = 560;
            const int smh = 360;
            const int smx = mx + (mw - smw) / 2;
            const int smy = my + (mh - smh) / 2;
            RectPx smrc{smx, smy, smw, smh};
            FillRectColor(hdc, smrc, {244, 245, 247});

            const auto sub = dlg.submodal_activo();
            std::string sub_title = "Configuración";
            if (sub == SubmodalDatosGenerales::Normas) sub_title = "Normas para el cálculo de la estructura";
            else if (sub == SubmodalDatosGenerales::Madera) sub_title = "Perfiles de madera — Clase resistente y clase de servicio";
            else if (sub == SubmodalDatosGenerales::Aluminio) sub_title = "Perfiles de aluminio extruido — Aleación y temple";
            else if (sub == SubmodalDatosGenerales::SismoDinamico) sub_title = "Acción sísmica dinámica — Análisis modal espectral";
            else if (sub == SubmodalDatosGenerales::ResistenciaFuego) sub_title = "Comprobación de resistencia al fuego";
            else if (sub == SubmodalDatosGenerales::HormigonArmado) sub_title = "Hormigón armado — Árido, recubrimientos y mermas";
            else if (sub == SubmodalDatosGenerales::HipotesisAdicionales) sub_title = "Hipótesis adicionales (Sobrecarga, Viento, Nieve, Sismo)";
            else if (sub == SubmodalDatosGenerales::OpcionesCalculo) sub_title = "Opciones de cálculo y Sistema de Unidades";

            draw_cype_title_bar(smrc, sub_title, "DG_SUB_CLOSE");
            DrawBorderRect(hdc, smrc, {90, 20, 20});

            RectPx sbody{smx + 12, smy + 38, smw - 24, smh - 82};
            FillRectColor(hdc, sbody, {255, 255, 255});
            DrawBorderRect(hdc, sbody, {195, 200, 208});

            if (sub == SubmodalDatosGenerales::Normas) {
                DrawTextUtf8(hdc, {sbody.x + 12, sbody.y + 8, sbody.width - 24, 20},
                             "Asistentes normativos rápidos (configuran todas las normas a la vez):",
                             {20, 48, 92}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
                draw_cype_button({sbody.x + 12,  sbody.y + 32, 162, 26}, "España (CE / CTE)",     "DG_PRESET_ESP");
                draw_cype_button({sbody.x + 184, sbody.y + 32, 162, 26}, "Eurocódigos (EN)",      "DG_PRESET_EURO");
                draw_cype_button({sbody.x + 356, sbody.y + 32, 168, 26}, "ACI / AISC / NDS (US)", "DG_PRESET_USA");

                DrawTextUtf8(hdc, {sbody.x + 12, sbody.y + 72, 180, 22}, "Hormigón:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                draw_cype_combo({sbody.x + 200, sbody.y + 72, 320, 22}, GuiDropdownId::NormaHormigon, dg.norma_hormigon, "DD_OPEN_NORMA_HORM");

                DrawTextUtf8(hdc, {sbody.x + 12, sbody.y + 102, 180, 22}, "Acero laminado y armado:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                draw_cype_combo({sbody.x + 200, sbody.y + 102, 320, 22}, GuiDropdownId::NormaAceroLaminado, dg.norma_acero_laminado, "DD_OPEN_NORMA_LAM");

                DrawTextUtf8(hdc, {sbody.x + 12, sbody.y + 132, 180, 22}, "Acero conformado:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                draw_cype_combo({sbody.x + 200, sbody.y + 132, 320, 22}, GuiDropdownId::NormaAceroConformado, dg.norma_acero_conformado, "DD_OPEN_NORMA_CONF");

                DrawTextUtf8(hdc, {sbody.x + 12, sbody.y + 162, 180, 22}, "Madera:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                draw_cype_combo({sbody.x + 200, sbody.y + 162, 320, 22}, GuiDropdownId::NormaMadera, dg.norma_madera, "DD_OPEN_NORMA_MAD");

                DrawTextUtf8(hdc, {sbody.x + 12, sbody.y + 192, 180, 22}, "Aluminio extruido:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                draw_cype_combo({sbody.x + 200, sbody.y + 192, 320, 22}, GuiDropdownId::NormaAluminio, dg.norma_aluminio, "DD_OPEN_NORMA_ALU");

                DrawTextUtf8(hdc, {sbody.x + 12, sbody.y + 222, 180, 22}, "Acciones sísmicas:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                draw_cype_combo({sbody.x + 200, sbody.y + 222, 320, 22}, GuiDropdownId::NormaSismo, dg.norma_sismo, "DD_OPEN_NORMA_SISMO");
            } else if (sub == SubmodalDatosGenerales::Madera) {
                DrawTextUtf8(hdc, {sbody.x + 16, sbody.y + 20, 220, 22}, "Normativa activa de madera:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                draw_cype_combo({sbody.x + 240, sbody.y + 20, 270, 22}, GuiDropdownId::NormaMadera, dg.norma_madera, "DD_OPEN_NORMA_MAD");

                DrawTextUtf8(hdc, {sbody.x + 16, sbody.y + 62, 220, 22}, "Clase resistente de la madera:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                draw_cype_combo({sbody.x + 240, sbody.y + 62, 270, 22}, GuiDropdownId::MaderaClase, dg.madera, "DD_OPEN_MADERA_CLASE");

                DrawTextUtf8(hdc, {sbody.x + 16, sbody.y + 104, 220, 22}, "Clase de servicio (humedad):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                draw_cype_combo({sbody.x + 240, sbody.y + 104, 270, 22}, GuiDropdownId::MaderaServicio, dg.clase_servicio_madera, "DD_OPEN_MADERA_SERV");

                DrawTextUtf8(hdc, {sbody.x + 16, sbody.y + 150, sbody.width - 32, 90},
                             "• Madera aserrada (C18, C24, C30, D30, D40) y madera laminada encolada (GL24h, GL28h, GL32h).\r\n"
                             "• La clase de servicio (1: interior seco, 2: cubierto abierto, 3: intemperie) determina el factor kmod y kdef según Eurocódigo 5 / CTE DB SE-M.",
                             {65, 72, 84}, DT_LEFT | DT_TOP | DT_WORDBREAK, ctx->font_small);
            } else if (sub == SubmodalDatosGenerales::Aluminio) {
                DrawTextUtf8(hdc, {sbody.x + 16, sbody.y + 24, 220, 22}, "Normativa activa de aluminio:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                draw_cype_combo({sbody.x + 240, sbody.y + 24, 270, 22}, GuiDropdownId::NormaAluminio, dg.norma_aluminio, "DD_OPEN_NORMA_ALU");

                DrawTextUtf8(hdc, {sbody.x + 16, sbody.y + 70, 220, 22}, "Aleación y estado de entrega:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                draw_cype_combo({sbody.x + 240, sbody.y + 70, 270, 22}, GuiDropdownId::AluminioAleacion, dg.aluminio, "DD_OPEN_ALU_ALEACION");

                DrawTextUtf8(hdc, {sbody.x + 16, sbody.y + 124, sbody.width - 32, 90},
                             "• Aleaciones estructurales disponibles según EN 1999-1-1 (Eurocódigo 9):\r\n"
                             "  EN AW-6061 T6, EN AW-6063 T6, EN AW-6082 T6, EN AW-5083 O y EN AW-7075 T6.\r\n"
                             "• Se consideran las propiedades mecánicas f0, fu y reducción en zona afectada térmicamente (HAZ).",
                             {65, 72, 84}, DT_LEFT | DT_TOP | DT_WORDBREAK, ctx->font_small);
            } else if (sub == SubmodalDatosGenerales::SismoDinamico) {
                auto& cs = dlg.config_sismo_mut();
                draw_cype_checkbox({sbody.x + 16, sbody.y + 16, 360, 22}, dg.con_sismo_dinamico,
                                   "Activar cálculo sísmico dinámico (Modal Espectral CQC)", "DG_TOGGLE_SISMO");

                DrawTextUtf8(hdc, {sbody.x + 16, sbody.y + 52, 220, 22}, "Norma sísmica:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                draw_cype_combo({sbody.x + 240, sbody.y + 52, 270, 22}, GuiDropdownId::NormaSismo, dg.norma_sismo, "DD_OPEN_NORMA_SISMO");

                DrawTextUtf8(hdc, {sbody.x + 16, sbody.y + 88, 260, 22}, "Aceleración sísmica básica (ag / g):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                draw_cype_edit_box({sbody.x + 280, sbody.y + 88, 90, 22}, GuiEditField::SismoAceleracionG,
                                   FormatDoubleCompact(cs.aceleracion_basica_ag_g, 2), "EDIT_SISMO_AG");

                DrawTextUtf8(hdc, {sbody.x + 16, sbody.y + 122, 260, 22}, "Coeficiente de contribución (K):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                draw_cype_edit_box({sbody.x + 280, sbody.y + 122, 90, 22}, GuiEditField::SismoFactorSueloS,
                                   FormatDoubleCompact(cs.coeficiente_contribucion_k, 2), "EDIT_SISMO_S");

                DrawTextUtf8(hdc, {sbody.x + 16, sbody.y + 156, 260, 22}, "Amortiguamiento relativo (%):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                draw_cype_edit_box({sbody.x + 280, sbody.y + 156, 90, 22}, GuiEditField::SismoAmortiguamientoPct,
                                   FormatDoubleCompact(cs.amortiguamiento_porcentaje, 1), "EDIT_SISMO_AMORT");

                DrawTextUtf8(hdc, {sbody.x + 16, sbody.y + 190, 260, 22}, "Factor de comportamiento (q / R):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                draw_cype_edit_box({sbody.x + 280, sbody.y + 190, 90, 22}, GuiEditField::SismoFactorQ,
                                   FormatDoubleCompact(cs.factor_comportamiento_qx, 2), "EDIT_SISMO_Q");
            } else if (sub == SubmodalDatosGenerales::ResistenciaFuego) {
                auto& cf = dlg.config_fuego_mut();
                draw_cype_checkbox({sbody.x + 16, sbody.y + 18, 380, 22}, dg.resistencia_al_fuego_activa,
                                   "Comprobar la resistencia al fuego de la estructura", "DG_TOGGLE_FUEGO");

                DrawTextUtf8(hdc, {sbody.x + 16, sbody.y + 60, 240, 22}, "Resistencia requerida (minutos):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                draw_cype_combo({sbody.x + 260, sbody.y + 60, 220, 22}, GuiDropdownId::FuegoResistenciaMin, dg.clase_resistencia_fuego, "DD_OPEN_FUEGO_MIN");

                DrawTextUtf8(hdc, {sbody.x + 16, sbody.y + 102, 240, 22}, "Temperatura crítica del acero (°C):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                draw_cype_edit_box({sbody.x + 260, sbody.y + 102, 100, 22}, GuiEditField::FuegoTempCriticaC,
                                   FormatDoubleCompact(cf.temperatura_critica_acero_c, 0), "EDIT_FUEGO_TEMP");

                draw_cype_checkbox({sbody.x + 16, sbody.y + 144, 420, 22},
                                   cf.tipo_proteccion_acero != codes::TipoRevestimientoIgnifugo::SinProteccion,
                                   "Considerar revestimiento / pintura intumescente de protección", "DG_TOGGLE_FUEGO_PROT");
            } else if (sub == SubmodalDatosGenerales::HormigonArmado) {
                DrawTextUtf8(hdc, {sbody.x + 16, sbody.y + 20, 220, 22}, "Acero en barras:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                draw_cype_combo({sbody.x + 240, sbody.y + 20, 260, 22}, GuiDropdownId::AceroBarras, dg.acero_barras, "DD_OPEN_ACERO_BARRAS");

                DrawTextUtf8(hdc, {sbody.x + 16, sbody.y + 60, 220, 22}, "Características del árido:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                draw_cype_combo({sbody.x + 240, sbody.y + 60, 260, 22}, GuiDropdownId::AridoHormigon, dg.caracteristicas_arido, "DD_OPEN_ARIDO");

                DrawTextUtf8(hdc, {sbody.x + 16, sbody.y + 100, 220, 22}, "Recubrimiento geométrico (cm):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                draw_cype_edit_box({sbody.x + 240, sbody.y + 100, 100, 22}, GuiEditField::HormigonRecubrimientoCm,
                                   FormatDoubleCompact(dg.recubrimiento_geometrico_cm, 1), "EDIT_DG_RECUB");

                DrawTextUtf8(hdc, {sbody.x + 16, sbody.y + 140, 220, 22}, "Porcentaje de mermas de acero (%):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                draw_cype_edit_box({sbody.x + 240, sbody.y + 140, 100, 22}, GuiEditField::HormigonMermaPct,
                                   FormatDoubleCompact(dg.merma_acero_pct, 1), "EDIT_DG_MERMA");
            } else if (sub == SubmodalDatosGenerales::HipotesisAdicionales) {
                DrawTextUtf8(hdc, {sbody.x + 14, sbody.y + 10, sbody.width - 28, 22},
                             "Hipótesis de carga definidas en la obra (pulse para añadir nuevas hipótesis):",
                             {20, 48, 92}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
                draw_cype_button({sbody.x + 14,  sbody.y + 38, 120, 26}, "+ Sobrecarga (Q)", "DG_ADD_HIP_Q");
                draw_cype_button({sbody.x + 142, sbody.y + 38, 120, 26}, "+ Viento (W)",     "DG_ADD_HIP_W");
                draw_cype_button({sbody.x + 270, sbody.y + 38, 120, 26}, "+ Nieve (N)",      "DG_ADD_HIP_N");
                draw_cype_button({sbody.x + 398, sbody.y + 38, 120, 26}, "+ Temperatura",    "DG_ADD_HIP_T");

                int hy = sbody.y + 76;
                for (const auto& h : ctx->app->obra().estructura().hipotesis) {
                    if (hy + 22 > sbody.bottom()) break;
                    DrawTextUtf8(hdc, {sbody.x + 18, hy, sbody.width - 36, 20},
                                 "• [" + h.codigo + "] " + h.descripcion,
                                 {30, 35, 44}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                    hy += 22;
                }
            } else if (sub == SubmodalDatosGenerales::OpcionesCalculo) {
                DrawTextUtf8(hdc, {sbody.x + 16, sbody.y + 18, 320, 22},
                             "Sistema de unidades de la obra:", {20, 48, 92}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
                draw_cype_radio({sbody.x + 20, sbody.y + 46, 360, 24},
                                dg.sistema_unidades == units::UnitSystem::SI,
                                "Sistema Internacional SI (kN, m, MPa)", "DG_UNIT_SI");
                draw_cype_radio({sbody.x + 20, sbody.y + 74, 360, 24},
                                dg.sistema_unidades == units::UnitSystem::MKS,
                                "Sistema Técnico MKS (t, m, kp/cm²)", "DG_UNIT_MKS");
                draw_cype_radio({sbody.x + 20, sbody.y + 102, 360, 24},
                                dg.sistema_unidades == units::UnitSystem::Imperial,
                                "Sistema Imperial (kip, ft, ksi)", "DG_UNIT_IMP");
            }

            draw_cype_button({smx + smw - 104, smy + smh - 34, 90, 24}, "Aceptar", "DG_SUB_CLOSE", true);
        }
    } else if (ctx->app->active_modal_dialog() == ActiveModalDialog::EstadosLimite) {
        // DIÁLOGO 4: Estados límite (05_dialog_step5.png) — 356 x 452
        const int mw = 380;
        const int mh = 460;
        const int mx = std::max(40, (win_w - mw) / 2);
        const int my = std::max(60, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, "Estados límite");
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        auto& el = ctx->app->dlg_datos_generales().draft_mut().estados_limite;

        RectPx grp_nieve{mx + 10, my + 36, mw - 20, 56};
        draw_cype_group_box(grp_nieve, "Categoría de uso de sobrecarga de nieve");
        draw_cype_combo({grp_nieve.x + 10, grp_nieve.y + 22, grp_nieve.width - 20, 22},
                        GuiDropdownId::EstadosLimiteNieve, el.categoria_uso_nieve, "DD_OPEN_EL_NIEVE");

        RectPx grp_elu{mx + 10, my + 100, mw - 20, 206};
        draw_cype_group_box(grp_elu, "Situaciones de proyecto E.L.U.");
        DrawTextUtf8(hdc, {grp_elu.x + 14, grp_elu.y + 24, 150, 20}, "Hormigón:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        DrawTextUtf8(hdc, {grp_elu.x + 180, grp_elu.y + 24, 150, 20}, "EHE-08", {60, 65, 75}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);

        DrawTextUtf8(hdc, {grp_elu.x + 14, grp_elu.y + 52, 150, 20}, "Elementos de cimentación:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        DrawTextUtf8(hdc, {grp_elu.x + 180, grp_elu.y + 52, 150, 20}, "CTE / EHE-08", {60, 65, 75}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);

        DrawTextUtf8(hdc, {grp_elu.x + 14, grp_elu.y + 80, 150, 20}, "Acero conformado:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        DrawTextUtf8(hdc, {grp_elu.x + 180, grp_elu.y + 80, 150, 20}, "CTE DB SE-A", {60, 65, 75}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);

        DrawTextUtf8(hdc, {grp_elu.x + 14, grp_elu.y + 108, 150, 20}, "Acero laminado y armado:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_radio({grp_elu.x + 180, grp_elu.y + 108, 60, 20}, el.criterio_acero_laminado == "CTE", "CTE", "EL_CRIT_CTE");
        draw_cype_radio({grp_elu.x + 250, grp_elu.y + 108, 60, 20}, el.criterio_acero_laminado == "EC",  "EC",  "EL_CRIT_EC");

        DrawTextUtf8(hdc, {grp_elu.x + 14, grp_elu.y + 136, 150, 20}, "Madera:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        DrawTextUtf8(hdc, {grp_elu.x + 180, grp_elu.y + 136, 150, 20}, "CTE DB SE-M", {60, 65, 75}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);

        DrawTextUtf8(hdc, {grp_elu.x + 14, grp_elu.y + 164, 150, 20}, "Aluminio Extruido:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        DrawTextUtf8(hdc, {grp_elu.x + 180, grp_elu.y + 164, 150, 20}, "Eurocódigo 9", {60, 65, 75}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);

        draw_cype_checkbox({mx + 16, my + 318, mw - 32, 24}, el.comprobar_desplazamientos,
                           "Desplazamientos (E.L.S.)", "EL_TOGGLE_DESPL");
        draw_cype_checkbox({mx + 16, my + 346, mw - 32, 24}, el.comprobar_tensiones_terreno,
                           "Tensiones sobre el terreno", "EL_TOGGLE_TERR");

        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar",  "EL_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "EL_BACK");
    } else if (ctx->app->active_modal_dialog() == ActiveModalDialog::CoordenadasExactas) {
        // DIÁLOGO 5 (Fase 14 / A-035): Cuadro Modal de Entrada Exacta de Coordenadas (X, Y, Z) o Incrementos (dX, dY, dZ)
        const int mw = 460;
        const int mh = 310;
        const int mx = std::max(40, (win_w - mw) / 2);
        const int my = std::max(60, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        const std::string tool_lbl = ctx->app->active_receptor_id().empty()
                                         ? "Nudo_Nuevo"
                                         : ctx->app->active_receptor_id();
        draw_cype_title_bar(mrc, "Introducción exacta de coordenadas 3D — " + tool_lbl);
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        const auto& dst = ctx->app->drawing_state();

        RectPx grp_mode{mx + 12, my + 36, mw - 24, 64};
        draw_cype_group_box(grp_mode, "Sistema de referencia de coordenadas");
        draw_cype_radio({grp_mode.x + 14, grp_mode.y + 18, grp_mode.width - 28, 20},
                        !dst.coord_input_relative,
                        "Coordenadas absolutas globales (X, Y, Z) en metros", "CAD_COORD_MODE_ABS");
        draw_cype_radio({grp_mode.x + 14, grp_mode.y + 38, grp_mode.width - 28, 20},
                        dst.coord_input_relative,
                        "Incrementos relativos (dX, dY, dZ) respecto al último punto", "CAD_COORD_MODE_REL");

        RectPx grp_vals{mx + 12, my + 106, mw - 24, 154};
        draw_cype_group_box(grp_vals, dst.coord_input_relative ? "Desplazamiento relativo (dX, dY, dZ)" : "Coordenadas globales (X, Y, Z)");

        const std::string lbl_x = dst.coord_input_relative ? "Incremento dX (m):" : "Coordenada X (m):";
        const std::string lbl_y = dst.coord_input_relative ? "Incremento dY (m):" : "Coordenada Y (m):";
        const std::string lbl_z = dst.coord_input_relative ? "Incremento dZ (m):" : "Coordenada Z (m):";

        DrawTextUtf8(hdc, {grp_vals.x + 16, grp_vals.y + 24, 160, 22}, lbl_x, {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_vals.x + 184, grp_vals.y + 24, 120, 22}, GuiEditField::CadModalCoordX,
                           FormatDoubleCompact(dst.coord_input_x_m, 3), "EDIT_CAD_MODAL_X");

        DrawTextUtf8(hdc, {grp_vals.x + 16, grp_vals.y + 58, 160, 22}, lbl_y, {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_vals.x + 184, grp_vals.y + 58, 120, 22}, GuiEditField::CadModalCoordY,
                           FormatDoubleCompact(dst.coord_input_y_m, 3), "EDIT_CAD_MODAL_Y");

        DrawTextUtf8(hdc, {grp_vals.x + 16, grp_vals.y + 92, 160, 22}, lbl_z, {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_vals.x + 184, grp_vals.y + 92, 120, 22}, GuiEditField::CadModalCoordZ,
                           FormatDoubleCompact(dst.coord_input_z_m, 3), "EDIT_CAD_MODAL_Z");

        if (dst.has_step1_point) {
            std::ostringstream ref_oss;
            ref_oss << std::fixed << std::setprecision(2)
                    << "Punto origen actual: (" << dst.step1_world_pos.x << ", "
                    << dst.step1_world_pos.y << ", " << dst.step1_world_pos.z << ") m";
            DrawTextUtf8(hdc, {grp_vals.x + 16, grp_vals.y + 124, grp_vals.width - 32, 20},
                         ref_oss.str(), {36, 114, 200}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        }

        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar",  "CAD_MODAL_XYZ_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    } else if (ctx->app->active_modal_dialog() == ActiveModalDialog::NudoVinculacionExterior) {
        // DIÁLOGO 6 (Fase 14 / A-036): Vinculación exterior de Nudo (`Nudo_Describir_Vinc_Ext`) — 680 x 520
        const int mw = 680;
        const int mh = 520;
        const int mx = std::max(30, (win_w - mw) / 2);
        const int my = std::max(40, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        auto& dlg_ve = ctx->app->dlg_vinc_ext_nudo();
        const std::uint32_t nid = dlg_ve.target_nudo_ids().empty() ? 0 : dlg_ve.target_nudo_ids().front();
        draw_cype_title_bar(mrc, "Vinculación exterior — Nudo N" + std::to_string(nid));
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        // Columna izquierda: 12 tipos de VinculacionExterior
        RectPx grp_tipos{mx + 12, my + 36, 330, mh - 84};
        draw_cype_group_box(grp_tipos, "Tipo de vinculación exterior (12 tipos)");
        for (int i = 0; i < 12; ++i) {
            const auto t = static_cast<model::VinculacionExterior>(i);
            draw_cype_radio({grp_tipos.x + 12, grp_tipos.y + 22 + i * 32, grp_tipos.width - 24, 24},
                            dlg_ve.tipo() == t,
                            DialogoVinculacionExteriorNudo::nombre_tipo(t),
                            "NVE_TIPO_" + std::to_string(i));
        }

        // Columna derecha: Coacciones por GDL, Constantes elásticas Kx..Ktz y Desplazamientos prescritos
        auto& dat = dlg_ve.datos_mut();
        RectPx grp_gdl{mx + 352, my + 36, mw - 364, 126};
        draw_cype_group_box(grp_gdl, "Coacciones por grado de libertad global");
        const char* gdl_names[6] = {"Ux (Despl. X)", "Uy (Despl. Y)", "Uz (Despl. Z)",
                                    "Rx (Giro X)",   "Ry (Giro Y)",   "Rz (Giro Z)"};
        for (int g = 0; g < 6; ++g) {
            const int gx_col = grp_gdl.x + 14 + (g % 2) * 148;
            const int gy_row = grp_gdl.y + 22 + (g / 2) * 30;
            draw_cype_checkbox({gx_col, gy_row, 140, 22}, dat.gdl_coaccionados[g],
                               gdl_names[g], "NVE_GDL_" + std::to_string(g));
        }

        RectPx grp_k{mx + 352, my + 168, mw - 364, 166};
        draw_cype_group_box(grp_k, "Constantes elásticas de muelle (kN/m y kN·m/rad)");
        DrawTextUtf8(hdc, {grp_k.x + 12, grp_k.y + 24, 72, 22}, "Kx (kN/m):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({grp_k.x + 84, grp_k.y + 24, 68, 22}, GuiEditField::NudoVincExtKx, FormatDoubleCompact(dat.kx_kn_m, 1), "EDIT_NVE_KX");
        DrawTextUtf8(hdc, {grp_k.x + 160, grp_k.y + 24, 80, 22}, "Kθx (kN·m/r):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({grp_k.x + 240, grp_k.y + 24, 64, 22}, GuiEditField::NudoVincExtKtx, FormatDoubleCompact(dat.ktx_knm_rad, 1), "EDIT_NVE_KTX");

        DrawTextUtf8(hdc, {grp_k.x + 12, grp_k.y + 56, 72, 22}, "Ky (kN/m):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({grp_k.x + 84, grp_k.y + 56, 68, 22}, GuiEditField::NudoVincExtKy, FormatDoubleCompact(dat.ky_kn_m, 1), "EDIT_NVE_KY");
        DrawTextUtf8(hdc, {grp_k.x + 160, grp_k.y + 56, 80, 22}, "Kθy (kN·m/r):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({grp_k.x + 240, grp_k.y + 56, 64, 22}, GuiEditField::NudoVincExtKty, FormatDoubleCompact(dat.kty_knm_rad, 1), "EDIT_NVE_KTY");

        DrawTextUtf8(hdc, {grp_k.x + 12, grp_k.y + 88, 72, 22}, "Kz (kN/m):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({grp_k.x + 84, grp_k.y + 88, 68, 22}, GuiEditField::NudoVincExtKz, FormatDoubleCompact(dat.kz_kn_m, 1), "EDIT_NVE_KZ");
        DrawTextUtf8(hdc, {grp_k.x + 160, grp_k.y + 88, 80, 22}, "Kθz (kN·m/r):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({grp_k.x + 240, grp_k.y + 88, 64, 22}, GuiEditField::NudoVincExtKtz, FormatDoubleCompact(dat.ktz_knm_rad, 1), "EDIT_NVE_KTZ");

        DrawTextUtf8(hdc, {grp_k.x + 12, grp_k.y + 124, 96, 22}, "Vector (nx,ny,nz):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({grp_k.x + 112, grp_k.y + 124, 58, 22}, GuiEditField::NudoVincExtVecX, FormatDoubleCompact(dat.vector_direccion_o_normal.x, 2), "EDIT_NVE_VX");
        draw_cype_edit_box({grp_k.x + 176, grp_k.y + 124, 58, 22}, GuiEditField::NudoVincExtVecY, FormatDoubleCompact(dat.vector_direccion_o_normal.y, 2), "EDIT_NVE_VY");
        draw_cype_edit_box({grp_k.x + 240, grp_k.y + 124, 64, 22}, GuiEditField::NudoVincExtVecZ, FormatDoubleCompact(dat.vector_direccion_o_normal.z, 2), "EDIT_NVE_VZ");

        RectPx grp_dp{mx + 352, my + 340, mw - 364, 132};
        draw_cype_group_box(grp_dp, "Desplazamientos prescritos y no linealidad");
        DrawTextUtf8(hdc, {grp_dp.x + 12, grp_dp.y + 24, 96, 22}, "Desp. (dx,dy,dz):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({grp_dp.x + 112, grp_dp.y + 24, 58, 22}, GuiEditField::NudoVincExtDespX, FormatDoubleCompact(dat.desp_prescrito_m.x, 4), "EDIT_NVE_DX");
        draw_cype_edit_box({grp_dp.x + 176, grp_dp.y + 24, 58, 22}, GuiEditField::NudoVincExtDespY, FormatDoubleCompact(dat.desp_prescrito_m.y, 4), "EDIT_NVE_DY");
        draw_cype_edit_box({grp_dp.x + 240, grp_dp.y + 24, 64, 22}, GuiEditField::NudoVincExtDespZ, FormatDoubleCompact(dat.desp_prescrito_m.z, 4), "EDIT_NVE_DZ");

        draw_cype_checkbox({grp_dp.x + 12, grp_dp.y + 58, 280, 22}, dat.giros_coaccionados,
                           "Coaccionar giros en deslizadera / apoyo", "NVE_TOGGLE_GIROS");
        draw_cype_checkbox({grp_dp.x + 12, grp_dp.y + 84, 140, 22}, dat.solo_compresion,
                           "Solo compresión", "NVE_TOGGLE_COMP");
        draw_cype_checkbox({grp_dp.x + 160, grp_dp.y + 84, 140, 22}, dat.solo_traccion,
                           "Solo tracción", "NVE_TOGGLE_TRAC");

        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar",  "MODAL_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    } else if (ctx->app->active_modal_dialog() == ActiveModalDialog::NudoVinculacionInterior) {
        // DIÁLOGO 7 (Fase 14 / A-036): Vinculación interior de Nudo (`Nudo_Describir_Vinc_Int`) — 460 x 300
        const int mw = 460;
        const int mh = 300;
        const int mx = std::max(40, (win_w - mw) / 2);
        const int my = std::max(60, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        auto& dlg_vi = ctx->app->dlg_vinc_int_nudo();
        const std::uint32_t nid = dlg_vi.target_nudo_ids().empty() ? 0 : dlg_vi.target_nudo_ids().front();
        draw_cype_title_bar(mrc, "Vinculación interior — Nudo N" + std::to_string(nid));
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        RectPx grp_t{mx + 12, my + 36, mw - 24, 118};
        draw_cype_group_box(grp_t, "Tipo de vinculación interior entre barras concurrentes");
        draw_cype_radio({grp_t.x + 16, grp_t.y + 22, grp_t.width - 32, 24},
                        dlg_vi.tipo() == model::TipoVinculacionInterior::Empotrado,
                        "Nudo empotrado rígido (α = 1.00)", "NVI_TIPO_EMP");
        draw_cype_radio({grp_t.x + 16, grp_t.y + 52, grp_t.width - 32, 24},
                        dlg_vi.tipo() == model::TipoVinculacionInterior::Articulado,
                        "Nudo articulado / rótula esférica (α = 0.00)", "NVI_TIPO_ART");
        draw_cype_radio({grp_t.x + 16, grp_t.y + 82, grp_t.width - 32, 24},
                        dlg_vi.tipo() == model::TipoVinculacionInterior::ParcialmenteEmpotrado,
                        "Nudo parcialmente empotrado (0.00 < α < 1.00)", "NVI_TIPO_PARC");

        RectPx grp_p{mx + 12, my + 162, mw - 24, 88};
        draw_cype_group_box(grp_p, "Grado de empotramiento y dimensión finita del nudo");
        DrawTextUtf8(hdc, {grp_p.x + 16, grp_p.y + 22, 250, 22}, "Grado de empotramiento α [0..1]:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_p.x + 280, grp_p.y + 22, 110, 22}, GuiEditField::NudoVincIntAlpha,
                           FormatDoubleCompact(dlg_vi.grado_empotramiento(), 3), "EDIT_NVI_ALPHA");

        DrawTextUtf8(hdc, {grp_p.x + 16, grp_p.y + 52, 250, 22}, "Radio de dimensión finita (m):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_p.x + 280, grp_p.y + 52, 110, 22}, GuiEditField::NudoVincIntRadio,
                           FormatDoubleCompact(dlg_vi.radio_dimension_finita_m(), 3), "EDIT_NVI_RADIO");

        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar",  "MODAL_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    } else if (ctx->app->active_modal_dialog() == ActiveModalDialog::BarraDescribirPerfil) {
        // DIÁLOGO 8 (Fase 14 / A-036): Describir perfil y material de Barra (`Barra_Describir` / `Barra_DescribirMaterial`) — 640 x 480
        const int mw = 640;
        const int mh = 480;
        const int mx = std::max(30, (win_w - mw) / 2);
        const int my = std::max(40, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        auto& dlg_db = ctx->app->dlg_describir_barra();
        const std::uint32_t bid = dlg_db.target_barra_ids().empty() ? 0 : dlg_db.target_barra_ids().front();
        draw_cype_title_bar(mrc, "Describir perfil y material — Barra B" + std::to_string(bid));
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        // Familia estructural (5 botones / radios: Acero laminado, Acero conformado, Madera, Aluminio, Hormigón)
        RectPx grp_fam{mx + 12, my + 36, mw - 24, 62};
        draw_cype_group_box(grp_fam, "Familia estructural del perfil");
        struct FamOpt { model::FamiliaMaterialPerfil fam; const char* label; const char* act; };
        const FamOpt fams[] = {
            {model::FamiliaMaterialPerfil::AceroLaminado,   "Acero laminado",   "BD_FAM_LAM"},
            {model::FamiliaMaterialPerfil::AceroConformado, "Acero conformado", "BD_FAM_CONF"},
            {model::FamiliaMaterialPerfil::Madera,          "Madera",           "BD_FAM_MAD"},
            {model::FamiliaMaterialPerfil::Aluminio,        "Aluminio",         "BD_FAM_ALU"},
            {model::FamiliaMaterialPerfil::Hormigon,        "Hormigón",         "BD_FAM_HORM"}
        };
        int fx = grp_fam.x + 12;
        for (const auto& fo : fams) {
            draw_cype_radio({fx, grp_fam.y + 24, 118, 24}, dlg_db.familia() == fo.fam, fo.label, fo.act);
            fx += 120;
        }

        // Serie, Perfil, Material y Disposición compuesta
        RectPx grp_sel{mx + 12, my + 104, mw - 24, 152};
        draw_cype_group_box(grp_sel, "Selección de serie, perfil normalizado, material y disposición");

        DrawTextUtf8(hdc, {grp_sel.x + 14, grp_sel.y + 24, 150, 22}, "Serie de perfiles:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_combo({grp_sel.x + 170, grp_sel.y + 24, 160, 22}, GuiDropdownId::BarraDescSerie, dlg_db.serie(), "DD_OPEN_BD_SERIE");

        DrawTextUtf8(hdc, {grp_sel.x + 344, grp_sel.y + 24, 64, 22}, "Perfil:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_combo({grp_sel.x + 410, grp_sel.y + 24, 190, 22}, GuiDropdownId::BarraDescPerfil, dlg_db.perfil(), "DD_OPEN_BD_PERFIL");

        DrawTextUtf8(hdc, {grp_sel.x + 14, grp_sel.y + 56, 150, 22}, "Material estructural:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_combo({grp_sel.x + 170, grp_sel.y + 56, 160, 22}, GuiDropdownId::BarraDescMaterial, dlg_db.material(), "DD_OPEN_BD_MAT");

        DrawTextUtf8(hdc, {grp_sel.x + 344, grp_sel.y + 56, 64, 22}, "Sección:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_combo({grp_sel.x + 410, grp_sel.y + 56, 190, 22}, GuiDropdownId::BarraDescDisposicionCompuesta,
                        DialogoDescribirPerfilBarra::nombre_disposicion_compuesta(dlg_db.disposicion_compuesta()),
                        "DD_OPEN_BD_DISP");

        DrawTextUtf8(hdc, {grp_sel.x + 14, grp_sel.y + 88, 150, 22}, "Separación perfiles (mm):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_sel.x + 170, grp_sel.y + 88, 80, 22}, GuiEditField::BarraDescSepPerfilesMm,
                           FormatDoubleCompact(dlg_db.separacion_perfiles_mm(), 1), "EDIT_BD_SEP_MM");

        DrawTextUtf8(hdc, {grp_sel.x + 280, grp_sel.y + 88, 170, 22}, "Separación presillas (m):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_sel.x + 455, grp_sel.y + 88, 80, 22}, GuiEditField::BarraDescSepPresillasM,
                           FormatDoubleCompact(dlg_db.separacion_presillas_m(), 2), "EDIT_BD_SEP_PRES");

        draw_cype_checkbox({grp_sel.x + 14, grp_sel.y + 120, 240, 22}, dlg_db.es_tirante(),
                           "Tirante (Elemento solo a tracción)", "BD_TOGGLE_TIRANTE");
        draw_cype_checkbox({grp_sel.x + 280, grp_sel.y + 120, 260, 22}, dlg_db.solo_compresion(),
                           "Puntal (Elemento solo a compresión)", "BD_TOGGLE_SOLO_COMP");

        // Cartelas en extremos
        auto& cart = dlg_db.cartelas_mut();
        RectPx grp_cart{mx + 12, my + 264, mw - 24, 166};
        draw_cype_group_box(grp_cart, "Cartelas de refuerzo en extremos de barra (CartelaExtremoBarra)");
        draw_cype_checkbox({grp_cart.x + 14, grp_cart.y + 24, 240, 22}, cart.activa_ini,
                           "Cartela en nudo inicial", "BD_TOGGLE_CART_INI");
        DrawTextUtf8(hdc, {grp_cart.x + 260, grp_cart.y + 24, 90, 22}, "Long. ini (m):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({grp_cart.x + 350, grp_cart.y + 24, 68, 22}, GuiEditField::BarraDescCartelaLongIniM,
                           FormatDoubleCompact(cart.longitud_ini_m, 2), "EDIT_BD_CL_INI");
        DrawTextUtf8(hdc, {grp_cart.x + 430, grp_cart.y + 24, 96, 22}, "Canto ad. (mm):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({grp_cart.x + 530, grp_cart.y + 24, 68, 22}, GuiEditField::BarraDescCartelaCantoIniMm,
                           FormatDoubleCompact(cart.canto_adicional_ini_mm, 0), "EDIT_BD_CH_INI");

        draw_cype_checkbox({grp_cart.x + 14, grp_cart.y + 58, 240, 22}, cart.activa_fin,
                           "Cartela en nudo final", "BD_TOGGLE_CART_FIN");
        DrawTextUtf8(hdc, {grp_cart.x + 260, grp_cart.y + 58, 90, 22}, "Long. fin (m):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({grp_cart.x + 350, grp_cart.y + 58, 68, 22}, GuiEditField::BarraDescCartelaLongFinM,
                           FormatDoubleCompact(cart.longitud_fin_m, 2), "EDIT_BD_CL_FIN");
        DrawTextUtf8(hdc, {grp_cart.x + 430, grp_cart.y + 58, 96, 22}, "Canto ad. (mm):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({grp_cart.x + 530, grp_cart.y + 58, 68, 22}, GuiEditField::BarraDescCartelaCantoFinMm,
                           FormatDoubleCompact(cart.canto_adicional_fin_mm, 0), "EDIT_BD_CH_FIN");

        draw_cype_checkbox({grp_cart.x + 14, grp_cart.y + 92, 360, 22}, cart.doble_cartela_sup_inf,
                           "Cartela doble simétrica (superior e inferior)", "BD_TOGGLE_CART_DOBLE");

        if (const auto* pinfo = ctx->app->obra().estructura().biblioteca_perfiles.find_profile(dlg_db.perfil())) {
            std::ostringstream poss;
            poss << std::fixed << std::setprecision(1)
                 << "Propiedades mecánicas " << pinfo->referencia << ": h=" << pinfo->h_mm << " mm, b=" << pinfo->b_mm
                 << " mm, A=" << pinfo->area_cm2 << " cm², Iy=" << pinfo->iy_cm4 << " cm⁴, Iz=" << pinfo->iz_cm4
                 << " cm⁴, Wel,y=" << pinfo->wely_cm3 << " cm³, Peso=" << pinfo->peso_kg_m << " kg/m";
            DrawTextUtf8(hdc, {grp_cart.x + 14, grp_cart.y + 126, grp_cart.width - 28, 26},
                         poss.str(), {20, 65, 130}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        }

        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar",  "MODAL_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    } else if (ctx->app->active_modal_dialog() == ActiveModalDialog::BarraDisposicion) {
        // DIÁLOGO 9 (Fase 14 / A-036): Describir disposición (`Barra_DescribirEnrase`) — 520 x 390
        const int mw = 520;
        const int mh = 390;
        const int mx = std::max(40, (win_w - mw) / 2);
        const int my = std::max(50, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        auto& dlg_dp = ctx->app->dlg_disposicion_barra();
        const std::uint32_t bid = dlg_dp.target_barra_ids().empty() ? 0 : dlg_dp.target_barra_ids().front();
        draw_cype_title_bar(mrc, "Describir disposición — Barra B" + std::to_string(bid));
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        RectPx grp_ang{mx + 12, my + 36, mw - 24, 62};
        draw_cype_group_box(grp_ang, "Ángulo de giro alrededor del eje longitudinal X");
        DrawTextUtf8(hdc, {grp_ang.x + 14, grp_ang.y + 24, 150, 22}, "Ángulo de giro θ (°):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_ang.x + 170, grp_ang.y + 24, 90, 22}, GuiEditField::BarraDispAnguloDeg,
                           FormatDoubleCompact(dlg_dp.angulo_giro_deg(), 2), "EDIT_BDISP_ANG");
        draw_cype_button({grp_ang.x + 274, grp_ang.y + 23, 52, 24}, "0°",   "BDISP_ANG_0");
        draw_cype_button({grp_ang.x + 332, grp_ang.y + 23, 52, 24}, "90°",  "BDISP_ANG_90");
        draw_cype_button({grp_ang.x + 390, grp_ang.y + 23, 52, 24}, "180°", "BDISP_ANG_180");

        RectPx grp_aj{mx + 12, my + 106, mw - 24, 132};
        draw_cype_group_box(grp_aj, "Punto de ajuste / enrase de la sección (9 puntos + CDG)");
        struct PtOpt { model::PuntoAjusteSeccion pt; const char* lbl; };
        const PtOpt pts[10] = {
            {model::PuntoAjusteSeccion::CentroGravedad,    "0: CDG"},
            {model::PuntoAjusteSeccion::SuperiorIzquierda, "1: Sup. Izq."},
            {model::PuntoAjusteSeccion::SuperiorCentro,    "2: Sup. Centro"},
            {model::PuntoAjusteSeccion::SuperiorDerecha,   "3: Sup. Der."},
            {model::PuntoAjusteSeccion::MedioIzquierda,    "4: Med. Izq."},
            {model::PuntoAjusteSeccion::MedioCentro,       "5: Centro Geom."},
            {model::PuntoAjusteSeccion::MedioDerecha,      "6: Med. Der."},
            {model::PuntoAjusteSeccion::InferiorIzquierda, "7: Inf. Izq."},
            {model::PuntoAjusteSeccion::InferiorCentro,    "8: Inf. Centro"},
            {model::PuntoAjusteSeccion::InferiorDerecha,   "9: Inf. Der."}
        };
        for (int i = 0; i < 10; ++i) {
            const int col = i % 3;
            const int row = i / 3;
            draw_cype_radio({grp_aj.x + 14 + col * 160, grp_aj.y + 22 + row * 26, 152, 22},
                            dlg_dp.punto_ajuste() == pts[i].pt, pts[i].lbl,
                            "BDISP_PT_" + std::to_string(i));
        }

        auto& disp = dlg_dp.disposicion_mut();
        RectPx grp_exc{mx + 12, my + 246, mw - 24, 96};
        draw_cype_group_box(grp_exc, "Desplazamientos excéntricos locales (dy, dz) en metros");
        DrawTextUtf8(hdc, {grp_exc.x + 14, grp_exc.y + 24, 130, 22}, "Extremo inicial dy:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_exc.x + 148, grp_exc.y + 24, 84, 22}, GuiEditField::BarraDispDespYIniM,
                           FormatDoubleCompact(disp.desp_y_ini_m, 3), "EDIT_BDISP_DY_INI");
        DrawTextUtf8(hdc, {grp_exc.x + 252, grp_exc.y + 24, 130, 22}, "Extremo inicial dz:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_exc.x + 386, grp_exc.y + 24, 84, 22}, GuiEditField::BarraDispDespZIniM,
                           FormatDoubleCompact(disp.desp_z_ini_m, 3), "EDIT_BDISP_DZ_INI");

        DrawTextUtf8(hdc, {grp_exc.x + 14, grp_exc.y + 58, 130, 22}, "Extremo final dy:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_exc.x + 148, grp_exc.y + 58, 84, 22}, GuiEditField::BarraDispDespYFinM,
                           FormatDoubleCompact(disp.desp_y_fin_m, 3), "EDIT_BDISP_DY_FIN");
        DrawTextUtf8(hdc, {grp_exc.x + 252, grp_exc.y + 58, 130, 22}, "Extremo final dz:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_exc.x + 386, grp_exc.y + 58, 84, 22}, GuiEditField::BarraDispDespZFinM,
                           FormatDoubleCompact(disp.desp_z_fin_m, 3), "EDIT_BDISP_DZ_FIN");

        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar",  "MODAL_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    } else if (ctx->app->active_modal_dialog() == ActiveModalDialog::BarraPandeo) {
        // DIÁLOGO 10 (Fase 14 / A-036): Pandeo de Barra (`Barra_Pandeo`) — 540 x 380
        const int mw = 540;
        const int mh = 380;
        const int mx = std::max(40, (win_w - mw) / 2);
        const int my = std::max(50, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        auto& dlg_pan = ctx->app->dlg_pandeo_barra();
        auto& dp = dlg_pan.datos_mut();
        const std::uint32_t bid = dlg_pan.target_barra_ids().empty() ? 0 : dlg_pan.target_barra_ids().front();
        draw_cype_title_bar(mrc, "Pandeo por compresión — Barra B" + std::to_string(bid));
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        RectPx grp_xy{mx + 12, my + 36, mw - 24, 108};
        draw_cype_group_box(grp_xy, "Plano XY local (Pandeo alrededor del eje débil Z)");
        draw_cype_radio({grp_xy.x + 14, grp_xy.y + 22, 130, 22}, dp.modo_xy == model::ModoCalculoPandeo::SinPandeo, "No pandea (β=0)", "BPAN_XY_NONE");
        draw_cype_radio({grp_xy.x + 152, grp_xy.y + 22, 160, 22}, dp.modo_xy == model::ModoCalculoPandeo::CoeficienteBetaUsuario, "Coeficiente βxy:", "BPAN_XY_BETA");
        draw_cype_edit_box({grp_xy.x + 318, grp_xy.y + 22, 80, 22}, GuiEditField::BarraPandeoBetaXY, FormatDoubleCompact(dp.beta_xy, 2), "EDIT_BPAN_BXY");
        draw_cype_radio({grp_xy.x + 152, grp_xy.y + 54, 160, 22}, dp.modo_xy == model::ModoCalculoPandeo::LongitudEfectivaLkUsuario, "Longitud Lk,xy (m):", "BPAN_XY_LK");
        draw_cype_edit_box({grp_xy.x + 318, grp_xy.y + 54, 80, 22}, GuiEditField::BarraPandeoLkXY, FormatDoubleCompact(dp.lk_xy_m, 2), "EDIT_BPAN_LKXY");

        RectPx grp_xz{mx + 12, my + 152, mw - 24, 108};
        draw_cype_group_box(grp_xz, "Plano XZ local (Pandeo alrededor del eje fuerte Y)");
        draw_cype_radio({grp_xz.x + 14, grp_xz.y + 22, 130, 22}, dp.modo_xz == model::ModoCalculoPandeo::SinPandeo, "No pandea (β=0)", "BPAN_XZ_NONE");
        draw_cype_radio({grp_xz.x + 152, grp_xz.y + 22, 160, 22}, dp.modo_xz == model::ModoCalculoPandeo::CoeficienteBetaUsuario, "Coeficiente βxz:", "BPAN_XZ_BETA");
        draw_cype_edit_box({grp_xz.x + 318, grp_xz.y + 22, 80, 22}, GuiEditField::BarraPandeoBetaXZ, FormatDoubleCompact(dp.beta_xz, 2), "EDIT_BPAN_BXZ");
        draw_cype_radio({grp_xz.x + 152, grp_xz.y + 54, 160, 22}, dp.modo_xz == model::ModoCalculoPandeo::LongitudEfectivaLkUsuario, "Longitud Lk,xz (m):", "BPAN_XZ_LK");
        draw_cype_edit_box({grp_xz.x + 318, grp_xz.y + 54, 80, 22}, GuiEditField::BarraPandeoLkXZ, FormatDoubleCompact(dp.lk_xz_m, 2), "EDIT_BPAN_LKXZ");

        RectPx grp_auto{mx + 12, my + 268, mw - 24, 64};
        draw_cype_group_box(grp_auto, "Cálculo automático aproximado (Julian-Lawrence / Wood)");
        draw_cype_button({grp_auto.x + 14, grp_auto.y + 24, 220, 26}, "Auto: Estructura intraslacional", "BPAN_AUTO_INTRASL");
        draw_cype_button({grp_auto.x + 250, grp_auto.y + 24, 220, 26}, "Auto: Estructura traslacional",   "BPAN_AUTO_TRASL");

        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar",  "MODAL_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    } else if (ctx->app->active_modal_dialog() == ActiveModalDialog::BarraPandeoLateral) {
        // DIÁLOGO 11 (Fase 14 / A-036): Pandeo lateral (`Barra_Pandeo_Lateral`) — 520 x 350
        const int mw = 520;
        const int mh = 350;
        const int mx = std::max(40, (win_w - mw) / 2);
        const int my = std::max(50, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        auto& dlg_pl = ctx->app->dlg_pandeo_lateral_barra();
        auto& dpl = dlg_pl.datos_mut();
        const std::uint32_t bid = dlg_pl.target_barra_ids().empty() ? 0 : dlg_pl.target_barra_ids().front();
        draw_cype_title_bar(mrc, "Pandeo lateral — Barra B" + std::to_string(bid));
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        RectPx grp_sup{mx + 12, my + 36, mw - 24, 82};
        draw_cype_group_box(grp_sup, "Ala superior");
        draw_cype_checkbox({grp_sup.x + 14, grp_sup.y + 22, 220, 22}, dpl.comprobar_ala_superior,
                           "Comprobar pandeo lateral", "BPL_TOGGLE_SUP");
        DrawTextUtf8(hdc, {grp_sup.x + 14, grp_sup.y + 48, 120, 22}, "Coeficiente βLT:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_sup.x + 138, grp_sup.y + 48, 80, 22}, GuiEditField::BarraPanLatBetaSup, FormatDoubleCompact(dpl.beta_lt_ala_sup, 2), "EDIT_BPL_BSUP");
        DrawTextUtf8(hdc, {grp_sup.x + 240, grp_sup.y + 48, 140, 22}, "Distancia arriostr. Lc (m):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_sup.x + 388, grp_sup.y + 48, 80, 22}, GuiEditField::BarraPanLatLcSup, FormatDoubleCompact(dpl.lc_ala_sup_m, 2), "EDIT_BPL_LCSUP");

        RectPx grp_inf{mx + 12, my + 126, mw - 24, 82};
        draw_cype_group_box(grp_inf, "Ala inferior");
        draw_cype_checkbox({grp_inf.x + 14, grp_inf.y + 22, 220, 22}, dpl.comprobar_ala_inferior,
                           "Comprobar pandeo lateral", "BPL_TOGGLE_INF");
        DrawTextUtf8(hdc, {grp_inf.x + 14, grp_inf.y + 48, 120, 22}, "Coeficiente βLT:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_inf.x + 138, grp_inf.y + 48, 80, 22}, GuiEditField::BarraPanLatBetaInf, FormatDoubleCompact(dpl.beta_lt_ala_inf, 2), "EDIT_BPL_BINF");
        DrawTextUtf8(hdc, {grp_inf.x + 240, grp_inf.y + 48, 140, 22}, "Distancia arriostr. Lc (m):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_inf.x + 388, grp_inf.y + 48, 80, 22}, GuiEditField::BarraPanLatLcInf, FormatDoubleCompact(dpl.lc_ala_inf_m, 2), "EDIT_BPL_LCINF");

        RectPx grp_c1{mx + 12, my + 216, mw - 24, 82};
        draw_cype_group_box(grp_c1, "Coeficiente de distribución de momentos flectores C1");
        draw_cype_checkbox({grp_c1.x + 14, grp_c1.y + 22, 340, 22}, dpl.calcular_c1_automatico,
                           "Calcular C1 automáticamente según ley de momentos", "BPL_TOGGLE_C1_AUTO");
        DrawTextUtf8(hdc, {grp_c1.x + 14, grp_c1.y + 48, 160, 22}, "Valor del factor C1:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_c1.x + 180, grp_c1.y + 48, 84, 22}, GuiEditField::BarraPanLatC1, FormatDoubleCompact(dpl.coeficiente_c1, 2), "EDIT_BPL_C1");

        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar",  "MODAL_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    } else if (ctx->app->active_modal_dialog() == ActiveModalDialog::BarraFlechaLimite) {
        // DIÁLOGO 12 (Fase 14 / A-036): Flecha límite (`Barra_Flecha_Limite`) — 560 x 380
        const int mw = 560;
        const int mh = 380;
        const int mx = std::max(40, (win_w - mw) / 2);
        const int my = std::max(50, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        auto& dlg_fl = ctx->app->dlg_flecha_barra();
        auto& dfl = dlg_fl.datos_mut();
        const std::uint32_t bid = dlg_fl.target_barra_ids().empty() ? 0 : dlg_fl.target_barra_ids().front();
        draw_cype_title_bar(mrc, "Flecha límite — Barra B" + std::to_string(bid));
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        RectPx grp_med{mx + 12, my + 36, mw - 24, 64};
        draw_cype_group_box(grp_med, "Tipo de medición de flecha");
        draw_cype_radio({grp_med.x + 14,  grp_med.y + 24, 170, 22}, dfl.tipo_medicion == model::TipoMedicionFlecha::SecanteEntreExtremos, "Secante entre extremos", "BFL_MED_SEC");
        draw_cype_radio({grp_med.x + 192, grp_med.y + 24, 165, 22}, dfl.tipo_medicion == model::TipoMedicionFlecha::TangenteExtremoInicial, "Tangente en nudo ini.", "BFL_MED_TINI");
        draw_cype_radio({grp_med.x + 364, grp_med.y + 24, 165, 22}, dfl.tipo_medicion == model::TipoMedicionFlecha::TangenteExtremoFinal, "Tangente en nudo fin.", "BFL_MED_TFIN");

        RectPx grp_lim{mx + 12, my + 108, mw - 24, 222};
        draw_cype_group_box(grp_lim, "Límites de flecha relativa (L / N) y absoluta (mm)");

        // 1. Flecha instantánea sobrecarga
        draw_cype_checkbox({grp_lim.x + 14, grp_lim.y + 26, 200, 22}, dfl.flecha_instantanea_sobrecarga.activa,
                           "Flecha instantánea (Q):", "BFL_TOGGLE_INST");
        DrawTextUtf8(hdc, {grp_lim.x + 220, grp_lim.y + 26, 36, 22}, "L /", {20, 22, 26}, DT_RIGHT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_lim.x + 262, grp_lim.y + 26, 74, 22}, GuiEditField::BarraFlechaInstLN,
                           FormatDoubleCompact(dfl.flecha_instantanea_sobrecarga.divisor_relativo_l_n, 0), "EDIT_BFL_INST_LN");
        DrawTextUtf8(hdc, {grp_lim.x + 350, grp_lim.y + 26, 80, 22}, "Abs. (mm):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_lim.x + 434, grp_lim.y + 26, 74, 22}, GuiEditField::BarraFlechaInstAbsMm,
                           FormatDoubleCompact(dfl.flecha_instantanea_sobrecarga.limite_absoluto_mm, 1), "EDIT_BFL_INST_ABS");

        // 2. Flecha activa
        draw_cype_checkbox({grp_lim.x + 14, grp_lim.y + 84, 200, 22}, dfl.flecha_activa.activa,
                           "Flecha activa:", "BFL_TOGGLE_ACT");
        DrawTextUtf8(hdc, {grp_lim.x + 220, grp_lim.y + 84, 36, 22}, "L /", {20, 22, 26}, DT_RIGHT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_lim.x + 262, grp_lim.y + 84, 74, 22}, GuiEditField::BarraFlechaActivaLN,
                           FormatDoubleCompact(dfl.flecha_activa.divisor_relativo_l_n, 0), "EDIT_BFL_ACT_LN");
        DrawTextUtf8(hdc, {grp_lim.x + 350, grp_lim.y + 84, 80, 22}, "Abs. (mm):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_lim.x + 434, grp_lim.y + 84, 74, 22}, GuiEditField::BarraFlechaActivaAbsMm,
                           FormatDoubleCompact(dfl.flecha_activa.limite_absoluto_mm, 1), "EDIT_BFL_ACT_ABS");

        // 3. Flecha total a plazo infinito
        draw_cype_checkbox({grp_lim.x + 14, grp_lim.y + 142, 200, 22}, dfl.flecha_total_plazo_infinito.activa,
                           "Flecha total (plazo inf.):", "BFL_TOGGLE_TOT");
        DrawTextUtf8(hdc, {grp_lim.x + 220, grp_lim.y + 142, 36, 22}, "L /", {20, 22, 26}, DT_RIGHT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_lim.x + 262, grp_lim.y + 142, 74, 22}, GuiEditField::BarraFlechaTotalLN,
                           FormatDoubleCompact(dfl.flecha_total_plazo_infinito.divisor_relativo_l_n, 0), "EDIT_BFL_TOT_LN");
        DrawTextUtf8(hdc, {grp_lim.x + 350, grp_lim.y + 142, 80, 22}, "Abs. (mm):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_lim.x + 434, grp_lim.y + 142, 74, 22}, GuiEditField::BarraFlechaTotalAbsMm,
                           FormatDoubleCompact(dfl.flecha_total_plazo_infinito.limite_absoluto_mm, 1), "EDIT_BFL_TOT_ABS");

        draw_cype_button({grp_lim.x + 14, grp_lim.y + 184, 150, 24}, "Preset L/300", "BFL_PRESET_300");
        draw_cype_button({grp_lim.x + 174, grp_lim.y + 184, 150, 24}, "Preset L/400", "BFL_PRESET_400");
        draw_cype_button({grp_lim.x + 334, grp_lim.y + 184, 150, 24}, "Preset L/500", "BFL_PRESET_500");

        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar",  "MODAL_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    } else if (ctx->app->active_modal_dialog() == ActiveModalDialog::BarraEmpotramiento) {
        // DIÁLOGO 13 (Fase 14 / A-036): Empotramiento y articulaciones en extremos (`Barra_Articular` / `Barra_Empotramiento_Extremos_Pieza`) — 580 x 390
        const int mw = 580;
        const int mh = 390;
        const int mx = std::max(40, (win_w - mw) / 2);
        const int my = std::max(50, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        auto& dlg_em = ctx->app->dlg_empotramiento_barra();
        auto& dem = dlg_em.datos_mut();
        const std::uint32_t bid = dlg_em.target_barra_ids().empty() ? 0 : dlg_em.target_barra_ids().front();
        draw_cype_title_bar(mrc, "Empotramiento y articulaciones en extremos — Barra B" + std::to_string(bid));
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        RectPx grp_e{mx + 12, my + 36, mw - 24, 148};
        draw_cype_group_box(grp_e, "Coeficientes de empotramiento e [0.00 = Articulado .. 1.00 = Empotrado]");

        DrawTextUtf8(hdc, {grp_e.x + 14, grp_e.y + 24, 150, 22}, "Flexión plano XY ini.:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_e.x + 170, grp_e.y + 24, 80, 22}, GuiEditField::BarraEmpXYIni, FormatDoubleCompact(dem.emp_xy_ini, 2), "EDIT_BEM_XY_INI");
        DrawTextUtf8(hdc, {grp_e.x + 280, grp_e.y + 24, 150, 22}, "Flexión plano XY fin.:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_e.x + 436, grp_e.y + 24, 80, 22}, GuiEditField::BarraEmpXYFin, FormatDoubleCompact(dem.emp_xy_fin, 2), "EDIT_BEM_XY_FIN");

        DrawTextUtf8(hdc, {grp_e.x + 14, grp_e.y + 56, 150, 22}, "Flexión plano XZ ini.:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_e.x + 170, grp_e.y + 56, 80, 22}, GuiEditField::BarraEmpXZIni, FormatDoubleCompact(dem.emp_xz_ini, 2), "EDIT_BEM_XZ_INI");
        DrawTextUtf8(hdc, {grp_e.x + 280, grp_e.y + 56, 150, 22}, "Flexión plano XZ fin.:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_e.x + 436, grp_e.y + 56, 80, 22}, GuiEditField::BarraEmpXZFin, FormatDoubleCompact(dem.emp_xz_fin, 2), "EDIT_BEM_XZ_FIN");

        DrawTextUtf8(hdc, {grp_e.x + 14, grp_e.y + 88, 150, 22}, "Torsión extremo ini.:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_e.x + 170, grp_e.y + 88, 80, 22}, GuiEditField::BarraEmpTorsionIni, FormatDoubleCompact(dem.emp_torsion_ini, 2), "EDIT_BEM_T_INI");
        DrawTextUtf8(hdc, {grp_e.x + 280, grp_e.y + 88, 150, 22}, "Torsión extremo fin.:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_e.x + 436, grp_e.y + 88, 80, 22}, GuiEditField::BarraEmpTorsionFin, FormatDoubleCompact(dem.emp_torsion_fin, 2), "EDIT_BEM_T_FIN");

        draw_cype_button({grp_e.x + 14,  grp_e.y + 116, 160, 24}, "Articular nudo inicial", "BEM_ART_INI");
        draw_cype_button({grp_e.x + 188, grp_e.y + 116, 160, 24}, "Articular nudo final",   "BEM_ART_FIN");
        draw_cype_button({grp_e.x + 362, grp_e.y + 116, 174, 24}, "Empotrar ambos (e=1)",   "BEM_EMP_ALL");

        RectPx grp_kr{mx + 12, my + 192, mw - 24, 148};
        draw_cype_group_box(grp_kr, "Rigideces rotacionales explícitas Kθy, Kθz (kN·m/rad)");
        draw_cype_checkbox({grp_kr.x + 14, grp_kr.y + 22, 240, 22}, dem.usar_rigidez_rotacional_ini,
                           "Definir rigidez rotacional en nudo ini.", "BEM_TOGGLE_KR_INI");
        draw_cype_checkbox({grp_kr.x + 280, grp_kr.y + 22, 250, 22}, dem.usar_rigidez_rotacional_fin,
                           "Definir rigidez rotacional en nudo fin.", "BEM_TOGGLE_KR_FIN");

        DrawTextUtf8(hdc, {grp_kr.x + 14, grp_kr.y + 56, 150, 22}, "Kθ,xy ini. (kN·m/rad):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_kr.x + 170, grp_kr.y + 56, 80, 22}, GuiEditField::BarraKrotXYIni, FormatDoubleCompact(dem.k_rot_xy_ini_knm_rad, 1), "EDIT_BEM_KRXY_INI");
        DrawTextUtf8(hdc, {grp_kr.x + 280, grp_kr.y + 56, 150, 22}, "Kθ,xy fin. (kN·m/rad):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_kr.x + 436, grp_kr.y + 56, 80, 22}, GuiEditField::BarraKrotXYFin, FormatDoubleCompact(dem.k_rot_xy_fin_knm_rad, 1), "EDIT_BEM_KRXY_FIN");

        DrawTextUtf8(hdc, {grp_kr.x + 14, grp_kr.y + 88, 150, 22}, "Kθ,xz ini. (kN·m/rad):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_kr.x + 170, grp_kr.y + 88, 80, 22}, GuiEditField::BarraKrotXZIni, FormatDoubleCompact(dem.k_rot_xz_ini_knm_rad, 1), "EDIT_BEM_KRXZ_INI");
        DrawTextUtf8(hdc, {grp_kr.x + 280, grp_kr.y + 88, 150, 22}, "Kθ,xz fin. (kN·m/rad):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_kr.x + 436, grp_kr.y + 88, 80, 22}, GuiEditField::BarraKrotXZFin, FormatDoubleCompact(dem.k_rot_xz_fin_knm_rad, 1), "EDIT_BEM_KRXZ_FIN");

        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar",  "MODAL_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    } else if (ctx->app->active_modal_dialog() == ActiveModalDialog::CargaNudo) {
        // DIÁLOGO 14 (Fase 14 / A-037): Cargas y desplazamientos prescritos en Nudo (`DialogoCargaNudo`) — 560 x 430
        const int mw = 560;
        const int mh = 430;
        const int mx = std::max(40, (win_w - mw) / 2);
        const int my = std::max(50, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        auto& dlg_cn = ctx->app->dlg_carga_nudo();
        auto& cn = dlg_cn.carga_mut();
        const std::uint32_t nid = dlg_cn.target_nudo_ids().empty() ? 0 : dlg_cn.target_nudo_ids().front();
        draw_cype_title_bar(mrc, "Cargas y desplazamientos prescritos en nudo — Nudo N" + std::to_string(nid));
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        RectPx grp_hip{mx + 12, my + 36, mw - 24, 58};
        draw_cype_group_box(grp_hip, "Hipótesis de carga simple");
        DrawTextUtf8(hdc, {grp_hip.x + 14, grp_hip.y + 22, 130, 22}, "Hipótesis de carga:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_combo({grp_hip.x + 148, grp_hip.y + 22, 370, 22}, GuiDropdownId::CargaNudoHipotesis,
                        dlg_cn.current_hipotesis_label(ctx->app->obra()), "DD_OPEN_CN_HIP");

        RectPx grp_fm{mx + 12, my + 102, mw - 24, 132};
        draw_cype_group_box(grp_fm, "Fuerzas puntuales (kN) y Momentos puntuales (kN·m) en ejes generales");
        DrawTextUtf8(hdc, {grp_fm.x + 14, grp_fm.y + 24, 90, 22}, "Fx (kN):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_fm.x + 108, grp_fm.y + 24, 110, 22}, GuiEditField::CargaNudoFx, FormatDoubleCompact(cn.fuerzas_kn.x, 2), "EDIT_CN_FX");
        DrawTextUtf8(hdc, {grp_fm.x + 260, grp_fm.y + 24, 110, 22}, "Mx (kN·m):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_fm.x + 374, grp_fm.y + 24, 110, 22}, GuiEditField::CargaNudoMx, FormatDoubleCompact(cn.momentos_knm.x, 2), "EDIT_CN_MX");

        DrawTextUtf8(hdc, {grp_fm.x + 14, grp_fm.y + 58, 90, 22}, "Fy (kN):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_fm.x + 108, grp_fm.y + 58, 110, 22}, GuiEditField::CargaNudoFy, FormatDoubleCompact(cn.fuerzas_kn.y, 2), "EDIT_CN_FY");
        DrawTextUtf8(hdc, {grp_fm.x + 260, grp_fm.y + 58, 110, 22}, "My (kN·m):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_fm.x + 374, grp_fm.y + 58, 110, 22}, GuiEditField::CargaNudoMy, FormatDoubleCompact(cn.momentos_knm.y, 2), "EDIT_CN_MY");

        DrawTextUtf8(hdc, {grp_fm.x + 14, grp_fm.y + 92, 90, 22}, "Fz (kN):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_fm.x + 108, grp_fm.y + 92, 110, 22}, GuiEditField::CargaNudoFz, FormatDoubleCompact(cn.fuerzas_kn.z, 2), "EDIT_CN_FZ");
        DrawTextUtf8(hdc, {grp_fm.x + 260, grp_fm.y + 92, 110, 22}, "Mz (kN·m):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_fm.x + 374, grp_fm.y + 92, 110, 22}, GuiEditField::CargaNudoMz, FormatDoubleCompact(cn.momentos_knm.z, 2), "EDIT_CN_MZ");

        RectPx grp_dp{mx + 12, my + 242, mw - 24, 140};
        draw_cype_group_box(grp_dp, "Desplazamientos (m) y giros (rad) prescritos por hipótesis");
        draw_cype_checkbox({grp_dp.x + 14, grp_dp.y + 20, 420, 22}, cn.tiene_desplazamiento_prescrito,
                           "Aplicar desplazamientos y giros prescritos en esta hipótesis", "CN_TOGGLE_DESP");

        DrawTextUtf8(hdc, {grp_dp.x + 14, grp_dp.y + 52, 90, 22}, "dx (m):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({grp_dp.x + 76, grp_dp.y + 52, 82, 22}, GuiEditField::CargaNudoDespX, FormatDoubleCompact(cn.desp_prescrito_m.x, 4), "EDIT_CN_DX");
        DrawTextUtf8(hdc, {grp_dp.x + 178, grp_dp.y + 52, 60, 22}, "dy (m):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({grp_dp.x + 240, grp_dp.y + 52, 82, 22}, GuiEditField::CargaNudoDespY, FormatDoubleCompact(cn.desp_prescrito_m.y, 4), "EDIT_CN_DY");
        DrawTextUtf8(hdc, {grp_dp.x + 342, grp_dp.y + 52, 60, 22}, "dz (m):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({grp_dp.x + 404, grp_dp.y + 52, 82, 22}, GuiEditField::CargaNudoDespZ, FormatDoubleCompact(cn.desp_prescrito_m.z, 4), "EDIT_CN_DZ");

        DrawTextUtf8(hdc, {grp_dp.x + 14, grp_dp.y + 86, 62, 22}, "θx (rad):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({grp_dp.x + 76, grp_dp.y + 86, 82, 22}, GuiEditField::CargaNudoGiroX, FormatDoubleCompact(cn.giro_prescrito_rad.x, 4), "EDIT_CN_GX");
        DrawTextUtf8(hdc, {grp_dp.x + 178, grp_dp.y + 86, 62, 22}, "θy (rad):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({grp_dp.x + 240, grp_dp.y + 86, 82, 22}, GuiEditField::CargaNudoGiroY, FormatDoubleCompact(cn.giro_prescrito_rad.y, 4), "EDIT_CN_GY");
        DrawTextUtf8(hdc, {grp_dp.x + 342, grp_dp.y + 86, 62, 22}, "θz (rad):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({grp_dp.x + 404, grp_dp.y + 86, 82, 22}, GuiEditField::CargaNudoGiroZ, FormatDoubleCompact(cn.giro_prescrito_rad.z, 4), "EDIT_CN_GZ");

        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar",  "MODAL_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    } else if (ctx->app->active_modal_dialog() == ActiveModalDialog::CargaBarra) {
        // DIÁLOGO 15 (Fase 14 / A-037): Cargas sobre Barras (`DialogoCargaBarra`) — 640 x 470
        const int mw = 640;
        const int mh = 470;
        const int mx = std::max(30, (win_w - mw) / 2);
        const int my = std::max(40, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        auto& dlg_cb = ctx->app->dlg_carga_barra();
        auto& cb = dlg_cb.carga_mut();
        const std::uint32_t bid = dlg_cb.target_barra_ids().empty() ? 0 : dlg_cb.target_barra_ids().front();
        draw_cype_title_bar(mrc, "Cargas sobre barras — Barra B" + std::to_string(bid));
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        RectPx grp_top{mx + 12, my + 36, mw - 24, 92};
        draw_cype_group_box(grp_top, "Hipótesis y tipología de carga en barra");
        DrawTextUtf8(hdc, {grp_top.x + 14, grp_top.y + 22, 130, 22}, "Hipótesis de carga:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_combo({grp_top.x + 150, grp_top.y + 22, 446, 22}, GuiDropdownId::CargaBarraHipotesis,
                        dlg_cb.current_hipotesis_label(ctx->app->obra()), "DD_OPEN_CB_HIP");

        DrawTextUtf8(hdc, {grp_top.x + 14, grp_top.y + 54, 130, 22}, "Tipo de carga:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_combo({grp_top.x + 150, grp_top.y + 54, 446, 22}, GuiDropdownId::CargaBarraTipo,
                        DialogoCargaBarra::nombre_tipo(dlg_cb.tipo()), "DD_OPEN_CB_TIPO");

        RectPx grp_val{mx + 12, my + 136, mw - 24, 100};
        draw_cype_group_box(grp_val, "Magnitud de la carga y posiciones relativas [0.00 .. 1.00]");
        DrawTextUtf8(hdc, {grp_val.x + 14, grp_val.y + 24, 170, 22}, "Valor inicial q_ini / P / M:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_val.x + 188, grp_val.y + 24, 100, 22}, GuiEditField::CargaBarraQIni, FormatDoubleCompact(cb.q_ini_kn_m, 2), "EDIT_CB_QINI");
        DrawTextUtf8(hdc, {grp_val.x + 312, grp_val.y + 24, 160, 22}, "Valor final q_fin (kN/m):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_val.x + 480, grp_val.y + 24, 100, 22}, GuiEditField::CargaBarraQFin, FormatDoubleCompact(cb.q_fin_kn_m, 2), "EDIT_CB_QFIN");

        DrawTextUtf8(hdc, {grp_val.x + 14, grp_val.y + 60, 170, 22}, "Posición rel. inicial x_ini:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_val.x + 188, grp_val.y + 60, 100, 22}, GuiEditField::CargaBarraXIni, FormatDoubleCompact(cb.x_ini_rel, 3), "EDIT_CB_XINI");
        DrawTextUtf8(hdc, {grp_val.x + 312, grp_val.y + 60, 160, 22}, "Posición rel. final x_fin:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_val.x + 480, grp_val.y + 60, 100, 22}, GuiEditField::CargaBarraXFin, FormatDoubleCompact(cb.x_fin_rel, 3), "EDIT_CB_XFIN");

        RectPx grp_dir{mx + 12, my + 244, mw - 24, 92};
        draw_cype_group_box(grp_dir, "Sistema de ejes y vector dirección (ux, uy, uz)");
        draw_cype_radio({grp_dir.x + 14,  grp_dir.y + 22, 180, 22}, dlg_cb.sistema_ejes() == model::SistemaEjesCarga::Generales, "Ejes generales", "CB_EJES_GEN");
        draw_cype_radio({grp_dir.x + 206, grp_dir.y + 22, 180, 22}, dlg_cb.sistema_ejes() == model::SistemaEjesCarga::LocalesElemento, "Ejes locales", "CB_EJES_LOC");
        draw_cype_radio({grp_dir.x + 398, grp_dir.y + 22, 200, 22}, dlg_cb.sistema_ejes() == model::SistemaEjesCarga::ProyeccionPlanta, "Proyección horizontal", "CB_EJES_PROY");

        DrawTextUtf8(hdc, {grp_dir.x + 14, grp_dir.y + 56, 120, 22}, "Dirección (ux,uy,uz):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({grp_dir.x + 138, grp_dir.y + 56, 70, 22}, GuiEditField::CargaBarraDirX, FormatDoubleCompact(cb.direccion.x, 2), "EDIT_CB_UX");
        draw_cype_edit_box({grp_dir.x + 216, grp_dir.y + 56, 70, 22}, GuiEditField::CargaBarraDirY, FormatDoubleCompact(cb.direccion.y, 2), "EDIT_CB_UY");
        draw_cype_edit_box({grp_dir.x + 294, grp_dir.y + 56, 70, 22}, GuiEditField::CargaBarraDirZ, FormatDoubleCompact(cb.direccion.z, 2), "EDIT_CB_UZ");
        draw_cype_button({grp_dir.x + 378, grp_dir.y + 55, 64, 24}, "-Z Grav.", "CB_DIR_NEG_Z");
        draw_cype_button({grp_dir.x + 448, grp_dir.y + 55, 64, 24}, "+X",       "CB_DIR_POS_X");
        draw_cype_button({grp_dir.x + 518, grp_dir.y + 55, 64, 24}, "+Y",       "CB_DIR_POS_Y");

        RectPx grp_esp{mx + 12, my + 344, mw - 24, 78};
        draw_cype_group_box(grp_esp, "Parámetros térmicos (ΔT) y de pretensado (Np, ep)");
        DrawTextUtf8(hdc, {grp_esp.x + 14, grp_esp.y + 24, 110, 22}, "ΔT unif. (°C):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({grp_esp.x + 106, grp_esp.y + 24, 64, 22}, GuiEditField::CargaBarraDTUnif, FormatDoubleCompact(cb.delta_temp_uniforme_c, 1), "EDIT_CB_DTU");
        DrawTextUtf8(hdc, {grp_esp.x + 180, grp_esp.y + 24, 96, 22}, "ΔT grad. (°C):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({grp_esp.x + 276, grp_esp.y + 24, 64, 22}, GuiEditField::CargaBarraDTGrad, FormatDoubleCompact(cb.delta_temp_gradiente_c, 1), "EDIT_CB_DTG");
        DrawTextUtf8(hdc, {grp_esp.x + 350, grp_esp.y + 24, 68, 22}, "Np (kN):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({grp_esp.x + 416, grp_esp.y + 24, 64, 22}, GuiEditField::CargaBarraPretNp, FormatDoubleCompact(cb.axil_pretensado_kn, 1), "EDIT_CB_NP");
        DrawTextUtf8(hdc, {grp_esp.x + 488, grp_esp.y + 24, 52, 22}, "ep (m):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({grp_esp.x + 540, grp_esp.y + 24, 62, 22}, GuiEditField::CargaBarraPretEp, FormatDoubleCompact(cb.excentricidad_pretensado_m, 3), "EDIT_CB_EP");

        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar",  "MODAL_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    } else if (ctx->app->active_modal_dialog() == ActiveModalDialog::CargaSuperficialPanyo) {
        // DIÁLOGO 16 (Fase 14 / A-037 + Fase 23 / A-064): Carga superficial y Propiedades de Paño (`DialogoCargaSuperficialPanyo`) — 680 x 560
        const int mw = 680;
        const int mh = 560;
        const int mx = std::max(40, (win_w - mw) / 2);
        const int my = std::max(36, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        auto& dlg_cp = ctx->app->dlg_carga_superficial_panyo();
        auto& cs = dlg_cp.carga_mut();
        const std::uint32_t pid = dlg_cp.target_panyo_ids().empty() ? 0 : dlg_cp.target_panyo_ids().front();
        draw_cype_title_bar(mrc, "Paño y Carga Superficial — Paño P" + std::to_string(pid) + " (" + dlg_cp.referencia_panyo() + ")");
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        RectPx grp_hip{mx + 12, my + 34, mw - 24, 118};
        draw_cype_group_box(grp_hip, "Hipótesis, ámbito superficial y ley de variación en el paño");
        DrawTextUtf8(hdc, {grp_hip.x + 14, grp_hip.y + 20, 140, 22}, "Hipótesis de carga:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_combo({grp_hip.x + 160, grp_hip.y + 20, 480, 22}, GuiDropdownId::CargaPanyoHipotesis,
                        dlg_cp.current_hipotesis_label(ctx->app->obra()), "DD_OPEN_CP_HIP");

        DrawTextUtf8(hdc, {grp_hip.x + 14, grp_hip.y + 50, 140, 22}, "Ámbito superficial:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_combo({grp_hip.x + 160, grp_hip.y + 50, 480, 22}, GuiDropdownId::CargaPanyoAmbito,
                        DialogoCargaSuperficialPanyo::nombre_ambito(dlg_cp.ambito()), "DD_OPEN_CP_AMB");

        DrawTextUtf8(hdc, {grp_hip.x + 14, grp_hip.y + 82, 140, 22}, "Modo de ley q(x,y):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_combo({grp_hip.x + 160, grp_hip.y + 82, 270, 22}, GuiDropdownId::CargaPanyoModoLey,
                        DialogoCargaSuperficialPanyo::nombre_modo_ley_variable(dlg_cp.modo_ley_variable()), "DD_OPEN_CP_MODO_LEY");
        draw_cype_checkbox({grp_hip.x + 444, grp_hip.y + 82, 198, 22}, dlg_cp.aplicar_carga_al_aceptar(),
                           "Aplicar carga al aceptar", "CP_TOGGLE_APPLY_LOAD");

        RectPx grp_q{mx + 12, my + 158, mw - 24, 118};
        draw_cype_group_box(grp_q, "Magnitud superficial (kN/m²), coeficientes lineales y anchos de banda oblicua");
        DrawTextUtf8(hdc, {grp_q.x + 14, grp_q.y + 22, 108, 22}, "q1 / C (kN/m²):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({grp_q.x + 124, grp_q.y + 22, 86, 22}, GuiEditField::CargaPanyoValorQ, FormatDoubleCompact(cs.valor_kn_m2, 2), "EDIT_CP_Q1");
        DrawTextUtf8(hdc, {grp_q.x + 224, grp_q.y + 22, 92, 22}, "q2 (kN/m²):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({grp_q.x + 318, grp_q.y + 22, 86, 22}, GuiEditField::CargaPanyoValorQ2, FormatDoubleCompact(cs.valor_q2_kn_m2, 2), "EDIT_CP_Q2");
        DrawTextUtf8(hdc, {grp_q.x + 418, grp_q.y + 22, 92, 22}, "q3 (kN/m²):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({grp_q.x + 512, grp_q.y + 22, 86, 22}, GuiEditField::CargaPanyoValorQ3, FormatDoubleCompact(cs.valor_q3_kn_m2, 2), "EDIT_CP_Q3");

        DrawTextUtf8(hdc, {grp_q.x + 14, grp_q.y + 54, 108, 22}, "Coef. A (kN/m³):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({grp_q.x + 124, grp_q.y + 54, 86, 22}, GuiEditField::CargaPanyoCoefLinealA, FormatDoubleCompact(cs.coef_lineal_a, 3), "EDIT_CP_COEF_A");
        DrawTextUtf8(hdc, {grp_q.x + 224, grp_q.y + 54, 108, 22}, "Coef. B (kN/m³):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({grp_q.x + 334, grp_q.y + 54, 86, 22}, GuiEditField::CargaPanyoCoefLinealB, FormatDoubleCompact(cs.coef_lineal_b, 3), "EDIT_CP_COEF_B");
        draw_cype_checkbox({grp_q.x + 432, grp_q.y + 54, 210, 22}, cs.es_variable,
                           "Ley variable activa", "CP_TOGGLE_VAR");

        DrawTextUtf8(hdc, {grp_q.x + 14, grp_q.y + 86, 128, 22}, "Banda b_izq / b_der (m):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({grp_q.x + 148, grp_q.y + 86, 80, 22}, GuiEditField::CargaPanyoAnchoBandaIzq, FormatDoubleCompact(cs.ancho_banda_izq_m, 2), "EDIT_CP_BAND_IZQ");
        draw_cype_edit_box({grp_q.x + 236, grp_q.y + 86, 80, 22}, GuiEditField::CargaPanyoAnchoBandaDer, FormatDoubleCompact(cs.ancho_banda_der_m, 2), "EDIT_CP_BAND_DER");

        RectPx grp_ej{mx + 12, my + 282, mw - 24, 86};
        draw_cype_group_box(grp_ej, "Sistema de ejes y dirección de carga (ux, uy, uz)");
        draw_cype_radio({grp_ej.x + 14,  grp_ej.y + 20, 220, 20}, !cs.en_ejes_locales_panyo, "Ejes generales (X, Y, Z)", "CP_EJES_GEN");
        draw_cype_radio({grp_ej.x + 250, grp_ej.y + 20, 240, 20}, cs.en_ejes_locales_panyo,  "Ejes locales del paño",   "CP_EJES_LOC");

        DrawTextUtf8(hdc, {grp_ej.x + 14, grp_ej.y + 50, 130, 22}, "Dirección (ux,uy,uz):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({grp_ej.x + 148, grp_ej.y + 50, 76, 22}, GuiEditField::CargaPanyoDirX, FormatDoubleCompact(cs.direccion.x, 2), "EDIT_CP_UX");
        draw_cype_edit_box({grp_ej.x + 232, grp_ej.y + 50, 76, 22}, GuiEditField::CargaPanyoDirY, FormatDoubleCompact(cs.direccion.y, 2), "EDIT_CP_UY");
        draw_cype_edit_box({grp_ej.x + 316, grp_ej.y + 50, 76, 22}, GuiEditField::CargaPanyoDirZ, FormatDoubleCompact(cs.direccion.z, 2), "EDIT_CP_UZ");
        draw_cype_button({grp_ej.x + 404, grp_ej.y + 49, 130, 24}, "Gravitatoria (-Z)", "CP_DIR_NEG_Z");

        RectPx grp_pan{mx + 12, my + 374, mw - 24, 136};
        draw_cype_group_box(grp_pan, "Propiedades del Paño: Referencia, Dirección de Reparto y Barras Tributarias Activas");
        DrawTextUtf8(hdc, {grp_pan.x + 14, grp_pan.y + 22, 84, 22}, "Referencia:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({grp_pan.x + 100, grp_pan.y + 22, 136, 22}, GuiEditField::CargaPanyoReferencia, dlg_cp.referencia_panyo(), "EDIT_CP_REF");
        draw_cype_radio({grp_pan.x + 250, grp_pan.y + 22, 175, 22},
                        dlg_cp.tipo_reparto_panyo() == model::TipoRepartoPanyo::Unidireccional,
                        "Unidireccional (1 dir.)", "CP_REP_UNI");
        draw_cype_radio({grp_pan.x + 432, grp_pan.y + 22, 210, 22},
                        dlg_cp.tipo_reparto_panyo() == model::TipoRepartoPanyo::BidireccionalIsotropo,
                        "Bidireccional isótropo", "CP_REP_BIDIR");

        const auto& drep = dlg_cp.direccion_reparto_panyo();
        DrawTextUtf8(hdc, {grp_pan.x + 14, grp_pan.y + 54, 290, 22},
                     "Dir. reparto: (" + FormatDoubleCompact(drep.x, 2) + ", " +
                     FormatDoubleCompact(drep.y, 2) + ", " + FormatDoubleCompact(drep.z, 2) + ")",
                     {20, 62, 110}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_button({grp_pan.x + 312, grp_pan.y + 52, 148, 24}, "Paralela a Arista 1", "CP_DIR_ARISTA_0");
        draw_cype_button({grp_pan.x + 468, grp_pan.y + 52, 148, 24}, "Paralela a Arista 2", "CP_DIR_ARISTA_1");

        DrawTextUtf8(hdc, {grp_pan.x + 14, grp_pan.y + 86, 128, 22}, "Barras tributarias:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        int bx = grp_pan.x + 144;
        for (std::size_t bi = 0; bi < dlg_cp.barras_candidatas_panyo().size() && bx + 64 < grp_pan.right() - 8; ++bi) {
            const std::uint32_t bid = dlg_cp.barras_candidatas_panyo()[bi];
            const bool excl = dlg_cp.es_barra_excluida(bid);
            const std::string lbl = (excl ? "[X] B" : "[OK] B") + std::to_string(bid);
            draw_cype_button({bx, grp_pan.y + 84, 62, 22}, lbl, "CP_TOG_BAR_" + std::to_string(bid), !excl);
            bx += 66;
        }
        const auto& eq = dlg_cp.ultimo_equilibrio();
        DrawTextUtf8(hdc, {grp_pan.x + 14, grp_pan.y + 111, grp_pan.width - 28, 20},
                     "Equilibrio estático reparto: |ΔF| = " + FormatDoubleCompact(eq.error_fuerza_kn, 5) +
                     " kN, |ΔM| = " + FormatDoubleCompact(eq.error_momento_knm, 5) + " kN·m",
                     eq.en_equilibrio ? RgbColor{22, 101, 52} : RgbColor{153, 27, 27},
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);

        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar",  "MODAL_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    } else if (ctx->app->active_modal_dialog() == ActiveModalDialog::CargaLamina) {
        // DIÁLOGO 17 (Fase 14 / A-037): Carga sobre Lámina MEF (`DialogoCargaLamina`) — 580 x 430
        const int mw = 580;
        const int mh = 430;
        const int mx = std::max(40, (win_w - mw) / 2);
        const int my = std::max(50, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        auto& dlg_cl = ctx->app->dlg_carga_lamina();
        auto& cl = dlg_cl.carga_mut();
        const std::uint32_t lid = dlg_cl.target_lamina_ids().empty() ? 0 : dlg_cl.target_lamina_ids().front();
        draw_cype_title_bar(mrc, "Cargas sobre láminas MEF — Lámina L" + std::to_string(lid));
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        RectPx grp_hip{mx + 12, my + 36, mw - 24, 92};
        draw_cype_group_box(grp_hip, "Hipótesis y tipo de carga en lámina");
        DrawTextUtf8(hdc, {grp_hip.x + 14, grp_hip.y + 22, 130, 22}, "Hipótesis de carga:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_combo({grp_hip.x + 150, grp_hip.y + 22, 390, 22}, GuiDropdownId::CargaLaminaHipotesis,
                        dlg_cl.current_hipotesis_label(ctx->app->obra()), "DD_OPEN_CL_HIP");

        DrawTextUtf8(hdc, {grp_hip.x + 14, grp_hip.y + 54, 130, 22}, "Tipo de carga:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_combo({grp_hip.x + 150, grp_hip.y + 54, 390, 22}, GuiDropdownId::CargaLaminaTipo,
                        DialogoCargaLamina::nombre_tipo(dlg_cl.tipo()), "DD_OPEN_CL_TIPO");

        RectPx grp_val{mx + 12, my + 136, mw - 24, 128};
        draw_cype_group_box(grp_val, "Magnitud q (kN/m² | kN | kN/m), sistema de ejes y dirección");
        DrawTextUtf8(hdc, {grp_val.x + 14, grp_val.y + 24, 150, 22}, "Magnitud q:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_val.x + 168, grp_val.y + 24, 110, 22}, GuiEditField::CargaLaminaValorQ, FormatDoubleCompact(cl.valor_kn_m2_o_kn, 2), "EDIT_CL_Q");
        draw_cype_radio({grp_val.x + 300, grp_val.y + 24, 120, 22}, dlg_cl.sistema_ejes() == model::SistemaEjesCarga::Generales, "Ejes generales", "CL_EJES_GEN");
        draw_cype_radio({grp_val.x + 428, grp_val.y + 24, 120, 22}, dlg_cl.sistema_ejes() == model::SistemaEjesCarga::LocalesElemento, "Ejes locales", "CL_EJES_LOC");

        DrawTextUtf8(hdc, {grp_val.x + 14, grp_val.y + 64, 130, 22}, "Dirección (ux,uy,uz):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({grp_val.x + 148, grp_val.y + 64, 76, 22}, GuiEditField::CargaLaminaDirX, FormatDoubleCompact(cl.direccion.x, 2), "EDIT_CL_UX");
        draw_cype_edit_box({grp_val.x + 232, grp_val.y + 64, 76, 22}, GuiEditField::CargaLaminaDirY, FormatDoubleCompact(cl.direccion.y, 2), "EDIT_CL_UY");
        draw_cype_edit_box({grp_val.x + 316, grp_val.y + 64, 76, 22}, GuiEditField::CargaLaminaDirZ, FormatDoubleCompact(cl.direccion.z, 2), "EDIT_CL_UZ");
        draw_cype_button({grp_val.x + 404, grp_val.y + 63, 130, 24}, "Gravitatoria (-Z)", "CL_DIR_NEG_Z");

        RectPx grp_t{mx + 12, my + 272, mw - 24, 108};
        draw_cype_group_box(grp_t, "Incremento térmico en lámina (ΔT uniforme y gradiente en espesor)");
        DrawTextUtf8(hdc, {grp_t.x + 14, grp_t.y + 30, 170, 22}, "ΔT uniforme (°C):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_t.x + 188, grp_t.y + 30, 90, 22}, GuiEditField::CargaLaminaDTUnif, FormatDoubleCompact(cl.delta_temp_uniforme_c, 1), "EDIT_CL_DTU");
        DrawTextUtf8(hdc, {grp_t.x + 296, grp_t.y + 30, 160, 22}, "ΔT gradiente (°C):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_t.x + 456, grp_t.y + 30, 86, 22}, GuiEditField::CargaLaminaDTGrad, FormatDoubleCompact(cl.delta_temp_gradiente_c, 1), "EDIT_CL_DTG");

        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar",  "MODAL_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    } else if (ctx->app->active_modal_dialog() == ActiveModalDialog::GeneradorPorticos) {
        // DIÁLOGO 18 (Fase 14 / A-038): Generador de Pórticos integrado (`ed3genport` / `DialogoGeneradorPorticos`) — 860 x 590
        const int mw = 860;
        const int mh = std::min(590, win_h - 36);
        const int mx = std::max(20, (win_w - mw) / 2);
        const int my = std::max(20, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        auto& dlg_gp = ctx->app->dlg_generador_porticos();
        auto& v_act = dlg_gp.vano_activo_mut();
        const auto& res_cor = dlg_gp.resultado_correas();
        draw_cype_title_bar(mrc, "Generador de Pórticos integrado (ed3genport) — Geometría, Correas, Nieve y Viento");
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        const int left_x = mx + 12;
        const int left_w = 510;
        const int right_x = mx + 530;
        const int right_w = mw - 542;

        // 1. Grupo Geometría de Pórticos y Vanos Adosados
        RectPx grp_geo{left_x, my + 36, left_w, 198};
        draw_cype_group_box(grp_geo, "1. Geometría de Pórticos y Vanos Adosados");

        DrawTextUtf8(hdc, {left_x + 12, grp_geo.y + 22, 130, 20}, "Número de pórticos:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({left_x + 146, grp_geo.y + 22, 64, 20}, GuiEditField::GenPortNumPorticos,
                           std::to_string(dlg_gp.numero_porticos()), "EDIT_GP_NUM_PORT");
        DrawTextUtf8(hdc, {left_x + 224, grp_geo.y + 22, 165, 20}, "Separación pórticos d (m):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({left_x + 394, grp_geo.y + 22, 74, 20}, GuiEditField::GenPortSeparacionM,
                           FormatDoubleCompact(dlg_gp.separacion_porticos_m(), 2), "EDIT_GP_SEP_M");

        // Selector de vano activo + botones Añadir / Eliminar vano adosado
        const std::string vano_lbl = "Vano " + std::to_string(dlg_gp.vano_activo_index() + 1) +
                                     " de " + std::to_string(dlg_gp.num_vanos());
        DrawTextUtf8(hdc, {left_x + 12, grp_geo.y + 50, 110, 22}, vano_lbl, {15, 55, 120}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
        draw_cype_button({left_x + 124, grp_geo.y + 50, 32, 22}, "<", "GP_VANO_PREV");
        draw_cype_button({left_x + 160, grp_geo.y + 50, 32, 22}, ">", "GP_VANO_NEXT");
        draw_cype_button({left_x + 202, grp_geo.y + 50, 146, 22}, "+ Añadir vano adosado", "GP_VANO_ADD");
        draw_cype_button({left_x + 356, grp_geo.y + 50, 140, 22}, "- Eliminar vano", "GP_VANO_DEL");

        DrawTextUtf8(hdc, {left_x + 12, grp_geo.y + 80, 130, 20}, "Tipología del vano:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_combo({left_x + 146, grp_geo.y + 80, 200, 20}, GuiDropdownId::GenPortTipologiaVano,
                        DialogoGeneradorPorticos::nombre_tipologia_vano(v_act.tipologia), "DD_OPEN_GP_TIP");
        DrawTextUtf8(hdc, {left_x + 356, grp_geo.y + 80, 74, 20}, "Luz L (m):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({left_x + 432, grp_geo.y + 80, 64, 20}, GuiEditField::GenPortVanoLuzM,
                           FormatDoubleCompact(v_act.luz_m, 2), "EDIT_GP_LUZ");

        DrawTextUtf8(hdc, {left_x + 12, grp_geo.y + 108, 108, 20}, "Pilar izq. H1 (m):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({left_x + 122, grp_geo.y + 108, 56, 20}, GuiEditField::GenPortVanoH1M,
                           FormatDoubleCompact(v_act.altura_pilar_izq_m, 2), "EDIT_GP_H1");
        DrawTextUtf8(hdc, {left_x + 188, grp_geo.y + 108, 108, 20}, "Pilar der. H2 (m):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({left_x + 298, grp_geo.y + 108, 56, 20}, GuiEditField::GenPortVanoH2M,
                           FormatDoubleCompact(v_act.altura_pilar_der_m, 2), "EDIT_GP_H2");
        DrawTextUtf8(hdc, {left_x + 362, grp_geo.y + 108, 70, 20}, "Cumbr. Hc:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({left_x + 432, grp_geo.y + 108, 64, 20}, GuiEditField::GenPortVanoHcM,
                           FormatDoubleCompact(v_act.altura_cumbrera_m, 2), "EDIT_GP_HC");

        draw_cype_checkbox({left_x + 12, grp_geo.y + 136, 175, 20}, dlg_gp.cerramiento_cubierta(),
                           "Cerramiento cubierta (kN/m²):", "GP_TOGGLE_CERR_CUB");
        draw_cype_edit_box({left_x + 190, grp_geo.y + 136, 56, 20}, GuiEditField::GenPortPesoCubierta,
                           FormatDoubleCompact(dlg_gp.peso_cerramiento_cubierta_kn_m2(), 2), "EDIT_GP_PESO_CUB");
        draw_cype_checkbox({left_x + 258, grp_geo.y + 136, 174, 20}, dlg_gp.cerramiento_lateral(),
                           "Cerramiento fachada (kN/m²):", "GP_TOGGLE_CERR_LAT");
        draw_cype_edit_box({left_x + 436, grp_geo.y + 136, 60, 20}, GuiEditField::GenPortPesoFachada,
                           FormatDoubleCompact(dlg_gp.peso_cerramiento_fachada_kn_m2(), 2), "EDIT_GP_PESO_FACH");

        DrawTextUtf8(hdc, {left_x + 12, grp_geo.y + 164, 230, 20}, "Sobrecarga uso cubierta G1 (kN/m²):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({left_x + 244, grp_geo.y + 164, 60, 20}, GuiEditField::GenPortSobrecargaCubierta,
                           FormatDoubleCompact(dlg_gp.sobrecarga_uso_cubierta_kn_m2(), 2), "EDIT_GP_SC_CUB");
        draw_cype_checkbox({left_x + 318, grp_geo.y + 164, 180, 20}, dlg_gp.config().apoyos_empotrados,
                           "Apoyos empotrados en base", "GP_TOGGLE_APOYOS_EMP");

        // 2. Grupo Correas de Cubierta y Fachada + Predimensionamiento en vivo
        RectPx grp_cor{left_x, my + 242, left_w, 148};
        draw_cype_group_box(grp_cor, "2. Correas de Cubierta y Fachada (Dimensionamiento en vivo)");

        DrawTextUtf8(hdc, {left_x + 12, grp_cor.y + 22, 95, 20}, "Serie correas:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_combo({left_x + 110, grp_cor.y + 22, 86, 20}, GuiDropdownId::GenPortSerieCorreas,
                        dlg_gp.serie_correas(), "DD_OPEN_GP_SERIE_COR");
        DrawTextUtf8(hdc, {left_x + 206, grp_cor.y + 22, 52, 20}, "Acero:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_combo({left_x + 260, grp_cor.y + 22, 86, 20}, GuiDropdownId::GenPortAceroCorreas,
                        dlg_gp.acero_correas(), "DD_OPEN_GP_ACERO_COR");
        DrawTextUtf8(hdc, {left_x + 356, grp_cor.y + 22, 76, 20}, "Separ. (m):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({left_x + 434, grp_cor.y + 22, 62, 20}, GuiEditField::GenPortSeparacionCorreasM,
                           FormatDoubleCompact(dlg_gp.separacion_correas_m(), 2), "EDIT_GP_SEP_COR");

        DrawTextUtf8(hdc, {left_x + 12, grp_cor.y + 52, 95, 20}, "Tipo fijación:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_combo({left_x + 110, grp_cor.y + 52, 160, 20}, GuiDropdownId::GenPortFijacionCorreas,
                        DialogoGeneradorPorticos::nombre_fijacion_correa(dlg_gp.fijacion_correas()), "DD_OPEN_GP_FIJ_COR");

        DrawTextUtf8(hdc, {left_x + 280, grp_cor.y + 52, 60, 20}, "Vanos:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_radio({left_x + 332, grp_cor.y + 52, 48, 20}, dlg_gp.num_vanos_continuos_correa() == 1, "1", "GP_COR_VANOS_1");
        draw_cype_radio({left_x + 386, grp_cor.y + 52, 48, 20}, dlg_gp.num_vanos_continuos_correa() == 2, "2", "GP_COR_VANOS_2");
        draw_cype_radio({left_x + 440, grp_cor.y + 52, 48, 20}, dlg_gp.num_vanos_continuos_correa() == 3, "3", "GP_COR_VANOS_3");

        draw_cype_button({left_x + 12, grp_cor.y + 82, 170, 24}, "Predimensionar correas", "GP_BTN_DIM_CORREAS", true);
        std::ostringstream cor_oss;
        cor_oss << std::fixed << std::setprecision(1)
                << "Perfil óptimo: " << res_cor.perfil_optimo
                << " | Tensión: " << res_cor.aprovechamiento_tension_pct << "% | Flecha: "
                << res_cor.aprovechamiento_flecha_pct << "% (" << (res_cor.cumple ? "CUMPLE" : "NO CUMPLE") << ")";
        DrawTextUtf8(hdc, {left_x + 190, grp_cor.y + 82, left_w - 200, 24}, cor_oss.str(),
                     res_cor.cumple ? RgbColor{22, 101, 52} : RgbColor{185, 28, 28},
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
        DrawTextUtf8(hdc, {left_x + 12, grp_cor.y + 114, left_w - 24, 20},
                     "Correas por faldón: " + std::to_string(res_cor.num_correas_por_faldon) +
                     " uds | Peso total correas nave: " + FormatDoubleCompact(res_cor.peso_total_correas_kg, 0) + " kg",
                     {60, 68, 80}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);

        // 3. Grupo Sobrecarga de Nieve y Acción de Viento (CTE DB SE-AE / EC1)
        RectPx grp_env{left_x, my + 398, left_w, 144};
        draw_cype_group_box(grp_env, "3. Sobrecarga de Nieve y Acción de Viento (CTE DB SE-AE / EC1)");

        draw_cype_checkbox({left_x + 12, grp_env.y + 22, 90, 20}, dlg_gp.con_sobrecarga_nieve(),
                           "Nieve — Zona:", "GP_TOGGLE_NIEVE");
        draw_cype_combo({left_x + 116, grp_env.y + 22, 86, 20}, GuiDropdownId::GenPortZonaNieve,
                        "Zona " + std::to_string(dlg_gp.zona_nieve()), "DD_OPEN_GP_ZONA_NIEVE");
        DrawTextUtf8(hdc, {left_x + 210, grp_env.y + 22, 76, 20}, "Altitud (m):", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({left_x + 286, grp_env.y + 22, 62, 20}, GuiEditField::GenPortAltitudNieveM,
                           FormatDoubleCompact(dlg_gp.altitud_nieve_m(), 0), "EDIT_GP_ALT_NIEVE");
        DrawTextUtf8(hdc, {left_x + 356, grp_env.y + 22, 70, 20}, "Coef. Ce:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_edit_box({left_x + 426, grp_env.y + 22, 68, 20}, GuiEditField::GenPortCoefExposicionNieveCe,
                           FormatDoubleCompact(dlg_gp.coef_exposicion_nieve_ce(), 2), "EDIT_GP_CE_NIEVE");

        draw_cype_checkbox({left_x + 12, grp_env.y + 54, 96, 20}, dlg_gp.con_viento(),
                           "Viento — Zona:", "GP_TOGGLE_VIENTO");
        draw_cype_combo({left_x + 116, grp_env.y + 54, 170, 20}, GuiDropdownId::GenPortZonaViento,
                        DialogoGeneradorPorticos::nombre_zona_viento(dlg_gp.zona_viento()), "DD_OPEN_GP_ZONA_VIENTO");
        DrawTextUtf8(hdc, {left_x + 294, grp_env.y + 54, 58, 20}, "Aspereza:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
        draw_cype_combo({left_x + 354, grp_env.y + 54, 142, 20}, GuiDropdownId::GenPortAsperezaViento,
                        DialogoGeneradorPorticos::nombre_grado_aspereza(dlg_gp.grado_aspereza_viento()), "DD_OPEN_GP_ASP_VIENTO");

        draw_cype_checkbox({left_x + 12, grp_env.y + 84, left_w - 24, 20}, dlg_gp.con_huecos_presion_interior(),
                           "Edificio con huecos / presión y succión interior (+cpi / -cpi -> 8 hipótesis V1..V8)",
                           "GP_TOGGLE_HUECOS_CPI");

        std::ostringstream clim_oss;
        clim_oss << std::fixed << std::setprecision(2)
                 << "Carga nieve horizontal sk = " << dlg_gp.config().carga_nieve_horizontal_sk_kn_m2
                 << " kN/m² | Presión dinámica viento qb = "
                 << dlg_gp.config().viento.presion_dinamica_basica_kn_m2() << " kN/m²";
        DrawTextUtf8(hdc, {left_x + 12, grp_env.y + 112, left_w - 24, 20}, clim_oss.str(),
                     {20, 65, 130}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);

        // 4. Panel derecho: Previsualización Alámbrica 3D actualizada dinámicamente + Resumen de Nave
        RectPx grp_prev{right_x, my + 36, right_w, 506};
        draw_cype_group_box(grp_prev, "Previsualización 3D de la Nave");

        RectPx canvas_rc{right_x + 10, my + 60, right_w - 20, 310};
        FillRectColor(hdc, canvas_rc, {30, 41, 59});
        DrawBorderRect(hdc, canvas_rc, {100, 116, 139});

        // Calcular bounding box del wireframe 3D para auto-escalar la vista isométrica
        const auto& segs = dlg_gp.preview_wireframe_3d();
        double min_ix = -10.0, max_ix = 20.0, min_iy = -10.0, max_iy = 15.0;
        if (!segs.empty()) {
            min_ix = 1e9; max_ix = -1e9; min_iy = 1e9; max_iy = -1e9;
            auto iso_xy = [](const core::Vec3d& p, double& ox, double& oy) {
                ox = p.x - p.y * 0.52;
                oy = p.x * 0.26 + p.y * 0.34 - p.z * 1.15;
            };
            for (const auto& s : segs) {
                double x0, y0, x1, y1;
                iso_xy(s.a, x0, y0);
                iso_xy(s.b, x1, y1);
                min_ix = std::min({min_ix, x0, x1});
                max_ix = std::max({max_ix, x0, x1});
                min_iy = std::min({min_iy, y0, y1});
                max_iy = std::max({max_iy, y0, y1});
            }
        }
        const double span_ix = std::max(1.0, max_ix - min_ix);
        const double span_iy = std::max(1.0, max_iy - min_iy);
        const double scale_px = std::min((canvas_rc.width - 36.0) / span_ix,
                                         (canvas_rc.height - 36.0) / span_iy);
        const double cx_mid = 0.5 * (min_ix + max_ix);
        const double cy_mid = 0.5 * (min_iy + max_iy);

        HPEN pen_gp = CreatePen(PS_SOLID, 2, RGB(56, 189, 248));
        HGDIOBJ old_gp_pen = SelectObject(hdc, pen_gp);
        for (const auto& s : segs) {
            const double ix0 = s.a.x - s.a.y * 0.52;
            const double iy0 = s.a.x * 0.26 + s.a.y * 0.34 - s.a.z * 1.15;
            const double ix1 = s.b.x - s.b.y * 0.52;
            const double iy1 = s.b.x * 0.26 + s.b.y * 0.34 - s.b.z * 1.15;
            const int px0 = static_cast<int>(canvas_rc.x + canvas_rc.width * 0.5 + (ix0 - cx_mid) * scale_px);
            const int py0 = static_cast<int>(canvas_rc.y + canvas_rc.height * 0.5 + (iy0 - cy_mid) * scale_px);
            const int px1 = static_cast<int>(canvas_rc.x + canvas_rc.width * 0.5 + (ix1 - cx_mid) * scale_px);
            const int py1 = static_cast<int>(canvas_rc.y + canvas_rc.height * 0.5 + (iy1 - cy_mid) * scale_px);
            MoveToEx(hdc, px0, py0, nullptr);
            LineTo(hdc, px1, py1);
        }
        SelectObject(hdc, old_gp_pen);
        DeleteObject(pen_gp);

        double ancho_total_m = 0.0;
        for (const auto& v : dlg_gp.config().vanos) ancho_total_m += v.luz_m;
        const double largo_total_m = static_cast<double>(dlg_gp.config().num_modulos_longitudinales) *
                                     dlg_gp.separacion_porticos_m();

        std::ostringstream info_oss;
        info_oss << std::fixed << std::setprecision(1)
                 << "• Pórticos transversales: " << dlg_gp.numero_porticos()
                 << " (Largo Y = " << largo_total_m << " m)\r\n"
                 << "• Vanos adosados: " << dlg_gp.num_vanos()
                 << " (Ancho total X = " << ancho_total_m << " m)\r\n"
                 << "• Pilares: " << v_act.perfil_pilares << " | Dinteles: " << v_act.perfil_dinteles << "\r\n"
                 << "• Correa óptima: " << res_cor.perfil_optimo << " (" << dlg_gp.acero_correas() << ")\r\n"
                 << "• Al pulsar Aceptar se exportarán los nudos, barras, paños, cargas e hipótesis a la Obra y se abrirán los Datos generales.";
        DrawTextUtf8(hdc, {right_x + 12, my + 380, right_w - 24, 152}, info_oss.str(),
                     {30, 41, 59}, DT_LEFT | DT_TOP | DT_WORDBREAK, ctx->font_small);

        draw_cype_button({mx + mw - 310, my + mh - 36, 106, 24}, "Aceptar",    "GP_CONFIRM_OK", true);
        draw_cype_button({mx + mw - 196, my + mh - 36, 88,  24}, "< Anterior", "MODAL_BACK");
        draw_cype_button({mx + mw - 100, my + mh - 36, 88,  24}, "Cancelar",   "MODAL_CANCEL");
    } else if (ctx->app->active_modal_dialog() == ActiveModalDialog::ImportacionDxfIfc) {
        // DIÁLOGO 19 (Fase 14 / A-038): Asistente de Importación DXF/TXT e IFC con Selector de Archivo (`GetOpenFileNameW`) — 600 x 340
        const int mw = 600;
        const int mh = 340;
        const int mx = std::max(40, (win_w - mw) / 2);
        const int my = std::max(60, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        const auto& wiz = ctx->app->wizard_nueva_obra();
        const bool is_ifc = (wiz.modo_seleccionado() == ModoCreacionNuevaObra::IntroduccionAutomaticaIFC);
        draw_cype_title_bar(mrc, is_ifc
            ? "Asistente de introducción automática BIM IFC (bimifc.dll / bimcenter.dll)"
            : "Asistente de importación de ficheros DXF, DWG y Texto (imporstr.dll)");
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        RectPx grp_file{mx + 12, my + 36, mw - 24, 118};
        draw_cype_group_box(grp_file, is_ifc ? "Selección de fichero BIM IFC (*.ifc)" : "Selección de fichero CAD / Texto (*.dxf; *.txt)");
        DrawTextUtf8(hdc, {grp_file.x + 14, grp_file.y + 24, grp_file.width - 28, 20},
                     "Ruta del fichero a importar (o pulse Examinar... para abrir el selector de Windows):",
                     {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_file.x + 14, grp_file.y + 50, grp_file.width - 124, 24},
                           GuiEditField::WizardImportPath, wiz.ruta_fichero_importacion(), "EDIT_WIZ_IMP_PATH");
        draw_cype_button({grp_file.right() - 102, grp_file.y + 49, 88, 26}, "Examinar...", "BTN_WIZ_BROWSE_IMPORT", true);

        DrawTextUtf8(hdc, {grp_file.x + 14, grp_file.y + 84, grp_file.width - 28, 22},
                     is_ifc ? "Filtro activo: Modelos BIM IFC (*.ifc)" : "Filtro activo: Ficheros DXF y Texto (*.dxf;*.txt)",
                     {70, 80, 95}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);

        RectPx grp_opt{mx + 12, my + 162, mw - 24, 126};
        draw_cype_group_box(grp_opt, "Opciones de generación de nudos y barras 3D");
        DrawTextUtf8(hdc, {grp_opt.x + 14, grp_opt.y + 26, 170, 22}, "Perfil asignado por defecto:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_opt.x + 190, grp_opt.y + 26, 110, 22},
                           GuiEditField::WizardImportPerfil, wiz.perfil_importacion_defecto(), "EDIT_WIZ_IMP_PERFIL");
        DrawTextUtf8(hdc, {grp_opt.x + 320, grp_opt.y + 26, 120, 22}, "Material por defecto:", {20, 22, 26}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_opt.x + 444, grp_opt.y + 26, 110, 22},
                           GuiEditField::WizardImportMaterial, wiz.material_importacion_defecto(), "EDIT_WIZ_IMP_MAT");

        DrawTextUtf8(hdc, {grp_opt.x + 14, grp_opt.y + 62, grp_opt.width - 28, 52},
                     "• Si el fichero existe en disco se importarán sus líneas/entidades (LINE en DXF, coordenadas X1 Y1 Z1 X2 Y2 Z2 en TXT, o IFCCOLUMN/IFCBEAM/IFCCARTESIANPOINT en IFC).\r\n"
                     "• Si la ruta se deja en blanco se generará la geometría estructural por defecto.",
                     {60, 68, 80}, DT_LEFT | DT_TOP | DT_WORDBREAK, ctx->font_small);

        draw_cype_button({mx + mw - 294, my + mh - 36, 88, 24}, "Aceptar",    "IMP_CONFIRM_OK", true);
        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "< Anterior", "MODAL_BACK");
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar",   "MODAL_CANCEL");
    } else if (ctx->app->active_modal_dialog() == ActiveModalDialog::ConsultaResultados3d) {
        // ====================================================================
        // Fase 14 (A-039): Diálogo Modal Interactivo de Consulta de Resultados 3D
        // ====================================================================
        const auto& dlg = ctx->app->dlg_consulta_resultados_3d();
        const int mw = DialogoConsultaResultados3d::kWidthPx;
        const int mh = DialogoConsultaResultados3d::kHeightPx;
        const int mx = std::max(40, (win_w - mw) / 2);
        const int my = std::max(36, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, "Consulta de Resultados 3D (Esfuerzos, Deformada, Isovalores y Reacciones)");
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        const RgbColor txt_dark{20, 22, 26};
        RectPx grp_caso{mx + 14, my + 36, mw - 28, 96};
        draw_cype_group_box(grp_caso, "1. Selección de Hipótesis / Combinación Activa (ELU, ELS, Sismo)");
        draw_cype_button({grp_caso.x + 12,  grp_caso.y + 26, 145, 24}, "Hipótesis Simple", "RES3D_CASO_HIP",
                         dlg.origen_caso() == cad::ModoOrigenDeformada::HipotesisSimple);
        draw_cype_button({grp_caso.x + 165, grp_caso.y + 26, 145, 24}, "Combinación ELU",  "RES3D_CASO_ELU",
                         dlg.origen_caso() == cad::ModoOrigenDeformada::Combinacion && dlg.caso_o_combinacion_id() == 1);
        draw_cype_button({grp_caso.x + 318, grp_caso.y + 26, 145, 24}, "Combinación ELS",  "RES3D_CASO_ELS",
                         dlg.origen_caso() == cad::ModoOrigenDeformada::Combinacion && dlg.caso_o_combinacion_id() > 1);
        draw_cype_button({grp_caso.x + 471, grp_caso.y + 26, 130, 24}, "Sismo / Modal",    "RES3D_CASO_SISMO",
                         dlg.origen_caso() == cad::ModoOrigenDeformada::ModoVibracionSismico);
        draw_cype_button({grp_caso.x + 609, grp_caso.y + 26, 130, 24}, "Pandeo Global",    "RES3D_CASO_PANDEO",
                         dlg.origen_caso() == cad::ModoOrigenDeformada::ModoPandeoGlobal);
        DrawTextUtf8(hdc, {grp_caso.x + 12, grp_caso.y + 62, grp_caso.width - 24, 22},
                     "Caso activo: " + dlg.current_case_label(ctx->app->obra(), ctx->app->last_solver_summary()),
                     {0, 88, 175}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);

        RectPx grp_bar{mx + 14, my + 140, mw - 28, 118};
        draw_cype_group_box(grp_bar, "2. Leyes y Envolventes de Esfuerzos en Barras 3D (N, Ty, Tz, Mt, My, Mz)");
        draw_cype_checkbox({grp_bar.x + 12, grp_bar.y + 26, 230, 20},
                           dlg.mostrar_diagramas_barras(), "Mostrar diagramas en barras", "RES3D_TOGGLE_BAR_DIAG");
        draw_cype_checkbox({grp_bar.x + 255, grp_bar.y + 26, 260, 20},
                           dlg.usar_envolvente_barras(), "Envolvente Máx/Mín", "RES3D_TOGGLE_BAR_ENV");
        DrawTextUtf8(hdc, {grp_bar.x + 530, grp_bar.y + 26, 115, 20}, "Escala diagrama:", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_bar.x + 648, grp_bar.y + 25, 85, 22}, GuiEditField::Res3dEscalaDiagramas,
                           FormatDoubleCompact(dlg.factor_escala_diagramas(), 2), "EDIT_RES3D_ESC_DIAG");

        const char* comp_labels[6] = {"Axil N", "Cortante Ty", "Cortante Tz", "Torsor Mt", "Flector My", "Flector Mz"};
        for (int c = 0; c < 6; ++c) {
            draw_cype_button({grp_bar.x + 12 + c * 122, grp_bar.y + 60, 116, 24}, comp_labels[c],
                             "RES3D_COMP_" + std::to_string(c),
                             static_cast<int>(dlg.componente_esfuerzo_barra()) == c);
        }

        RectPx grp_lam{mx + 14, my + 266, mw - 28, 102};
        draw_cype_group_box(grp_lam, "3. Mapas de Isovalores e Isolíneas en Láminas MEF (Von Mises / Wood-Armer)");
        draw_cype_checkbox({grp_lam.x + 12, grp_lam.y + 26, 230, 20},
                           dlg.mostrar_isovalores_laminas(), "Mostrar isovalores en láminas", "RES3D_TOGGLE_LAM_ISO");
        draw_cype_checkbox({grp_lam.x + 255, grp_lam.y + 26, 240, 20},
                           dlg.suavizar_isovalores_en_nudos(), "Suavizar valores en nudos", "RES3D_TOGGLE_LAM_SMOOTH");
        DrawTextUtf8(hdc, {grp_lam.x + 12, grp_lam.y + 58, 140, 22}, "Magnitud isovalor:", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        std::string mag_label = "Tensión de Von Mises Máx (MPa)";
        if (dlg.magnitud_isovalor_lamina() == cad::MagnitudIsovalorLamina::Desplazamiento_Total) mag_label = "Desplazamiento Total |U| (mm)";
        else if (dlg.magnitud_isovalor_lamina() == cad::MagnitudIsovalorLamina::Esfuerzo_Nx) mag_label = "Esfuerzo Axil Unitario Nx (kN/m)";
        else if (dlg.magnitud_isovalor_lamina() == cad::MagnitudIsovalorLamina::Momento_Mx) mag_label = "Momento Flector Unitario Mx (kN·m/m)";
        else if (dlg.magnitud_isovalor_lamina() == cad::MagnitudIsovalorLamina::Cuantia_WoodArmer_InfX) mag_label = "Cuantía Wood-Armer Cara Inf X (cm²/m)";
        else if (dlg.magnitud_isovalor_lamina() == cad::MagnitudIsovalorLamina::Cuantia_WoodArmer_SupX) mag_label = "Cuantía Wood-Armer Cara Sup X (cm²/m)";
        draw_cype_combo({grp_lam.x + 155, grp_lam.y + 57, 410, 22},
                        GuiDropdownId::Res3dMagnitudLamina, mag_label, "DD_OPEN_RES3D_MAG_LAM");

        RectPx grp_def{mx + 14, my + 376, mw - 28, 128};
        draw_cype_group_box(grp_def, "4. Deformada 3D, Reacciones en Apoyos y Coloreado por Aprovechamiento");
        draw_cype_checkbox({grp_def.x + 12, grp_def.y + 28, 230, 20},
                           dlg.mostrar_deformada_3d(), "Superponer Deformada 3D", "RES3D_TOGGLE_DEF");
        DrawTextUtf8(hdc, {grp_def.x + 255, grp_def.y + 28, 165, 20}, "Factor escala deformada:", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_def.x + 425, grp_def.y + 27, 95, 22}, GuiEditField::Res3dEscalaDeformada,
                           FormatDoubleCompact(dlg.factor_escala_deformada(), 1), "EDIT_RES3D_ESC_DEF");
        draw_cype_checkbox({grp_def.x + 12, grp_def.y + 58, 280, 20},
                           dlg.mostrar_reacciones_apoyos(), "Mostrar vectores de reacciones en apoyos", "RES3D_TOGGLE_REAC");
        draw_cype_checkbox({grp_def.x + 310, grp_def.y + 58, 360, 20},
                           dlg.colorear_por_aprovechamiento(), "Colorear barras por porcentaje de aprovechamiento ELU", "RES3D_TOGGLE_UTIL");

        std::ostringstream res_oss;
        res_oss << std::fixed << std::setprecision(2)
                << "Resumen en vivo: u_max = " << ctx->app->last_deformed_scene().desplazamiento_maximo_mm
                << " mm | Diagramas: " << ctx->app->last_bar_diagrams().size()
                << " barras | Isovalores: " << ctx->app->last_shell_isovalues().triangulos.size()
                << " triángulos | Reacciones: " << ctx->app->last_support_reactions().size() << " apoyos";
        DrawTextUtf8(hdc, {grp_def.x + 12, grp_def.y + 92, grp_def.width - 24, 20},
                     res_oss.str(), {15, 118, 60}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);

        draw_cype_button({mx + 14,       my + mh - 36, 118, 24},
                         ctx->app->animation_player().playing ? "|| Pausar Anim." : "▶ Animar sin(ωt)",
                         "ANIM_PLAY_PAUSE", ctx->app->animation_player().playing);
        draw_cype_button({mx + 138,      my + mh - 36, 94,  24}, "Paso +30°",        "ANIM_STEP");
        draw_cype_button({mx + 238,      my + mh - 36, 68,  24}, "Vel. 1x",          "ANIM_SPEED_1X");
        draw_cype_button({mx + 312,      my + mh - 36, 68,  24}, "Vel. 2x",          "ANIM_SPEED_2X");
        draw_cype_button({mx + mw - 310, my + mh - 36, 108, 24}, "Aplicar en vivo", "RES3D_APPLY_LIVE");
        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24},  "Aceptar",         "RES3D_CONFIRM_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24},  "Cerrar",          "MODAL_CANCEL");
    } else if (ctx->app->active_modal_dialog() == ActiveModalDialog::EdicionElementoCimentacion) {
        // ====================================================================
        // Fase 14 (A-039): Diálogo Modal Interactivo de Edición de Zapatas, Encepados y Vigas
        // ====================================================================
        const auto& dlg = ctx->app->dlg_edicion_cimentacion();
        const int mw = DialogoEdicionElementoCimentacion::kWidthPx;
        const int mh = DialogoEdicionElementoCimentacion::kHeightPx;
        const int mx = std::max(40, (win_w - mw) / 2);
        const int my = std::max(36, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        std::string title = "Edición y Comprobación de Zapata Aislada / Combinada (zptipos.dll)";
        if (dlg.modo() == ModoElementoCimentacionModal::Encepado) {
            title = "Edición y Comprobación de Encepado sobre Pilotes (encepado.dll)";
        } else if (dlg.modo() == ModoElementoCimentacionModal::VigaCimentacion) {
            title = "Edición y Comprobación de Viga de Atado / Centradora (vigacim.dll)";
        }
        draw_cype_title_bar(mrc, title);
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        const RgbColor txt_dark{20, 22, 26};
        RectPx grp_tipo{mx + 14, my + 36, mw - 28, 56};
        DrawBorderRect(hdc, grp_tipo, {195, 200, 208});
        draw_cype_button({grp_tipo.x + 12,  grp_tipo.y + 16, 210, 24}, "Zapata H.A. / H.M.", "CIM_MODO_ZAPATA",
                         dlg.modo() == ModoElementoCimentacionModal::Zapata);
        draw_cype_button({grp_tipo.x + 232, grp_tipo.y + 16, 210, 24}, "Encepado de Pilotes", "CIM_MODO_ENCEPADO",
                         dlg.modo() == ModoElementoCimentacionModal::Encepado);
        draw_cype_button({grp_tipo.x + 452, grp_tipo.y + 16, 240, 24}, "Viga de Atado / Centradora", "CIM_MODO_VIGA",
                         dlg.modo() == ModoElementoCimentacionModal::VigaCimentacion);

        RectPx grp_geo{mx + 14, my + 100, mw - 28, 136};
        draw_cype_group_box(grp_geo, "1. Dimensiones Geométricas y Parámetros Geotécnicos");

        double ax = 1.40, ly = 1.40, hz = 0.55;
        if (dlg.modo() == ModoElementoCimentacionModal::Zapata) {
            ax = dlg.zapata().ancho_x_m;
            ly = dlg.zapata().ancho_y_m;
            hz = dlg.zapata().canto_total_m;
        } else if (dlg.modo() == ModoElementoCimentacionModal::Encepado) {
            ax = dlg.encepado().ancho_x_m;
            ly = dlg.encepado().ancho_y_m;
            hz = dlg.encepado().canto_m;
        } else {
            ax = dlg.viga().seccion_armado.ancho_b_m;
            ly = dlg.viga().longitud_eje_a_eje_m;
            hz = dlg.viga().seccion_armado.canto_h_m;
        }

        DrawTextUtf8(hdc, {grp_geo.x + 14, grp_geo.y + 32, 130, 22}, "Ancho X / b (m):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_geo.x + 145, grp_geo.y + 31, 90, 22}, GuiEditField::CimAnchoXM,
                           FormatDoubleCompact(ax, 2), "EDIT_CIM_ANCHO_X");

        DrawTextUtf8(hdc, {grp_geo.x + 255, grp_geo.y + 32, 130, 22}, "Largo Y / L (m):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_geo.x + 385, grp_geo.y + 31, 90, 22}, GuiEditField::CimLargoYM,
                           FormatDoubleCompact(ly, 2), "EDIT_CIM_LARGO_Y");

        DrawTextUtf8(hdc, {grp_geo.x + 495, grp_geo.y + 32, 110, 22}, "Canto H (m):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_geo.x + 605, grp_geo.y + 31, 90, 22}, GuiEditField::CimCantoHM,
                           FormatDoubleCompact(hz, 2), "EDIT_CIM_CANTO_H");

        DrawTextUtf8(hdc, {grp_geo.x + 14, grp_geo.y + 70, 240, 22}, "Tensión admisible terreno (kPa):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_geo.x + 255, grp_geo.y + 69, 100, 22}, GuiEditField::CimTensionAdmKpa,
                           FormatDoubleCompact(dlg.tension_admisible_terreno_kpa(), 1), "EDIT_CIM_QADM");

        RectPx grp_arm{mx + 14, my + 244, mw - 28, 126};
        draw_cype_group_box(grp_arm, "2. Disposición de Armaduras Longitudinales y Transversales");

        std::uint32_t nx = 6, ny = 6;
        double dx = 12.0, dy = 12.0;
        if (dlg.modo() == ModoElementoCimentacionModal::Zapata) {
            nx = dlg.zapata().parrilla_inferior.num_barras_x;
            dx = dlg.zapata().parrilla_inferior.diametro_x_mm;
            ny = dlg.zapata().parrilla_inferior.num_barras_y;
            dy = dlg.zapata().parrilla_inferior.diametro_y_mm;
        } else if (dlg.modo() == ModoElementoCimentacionModal::Encepado) {
            nx = dlg.encepado().num_barras_tirante_ppal;
            dx = dlg.encepado().diametro_tirante_ppal_mm;
            ny = dlg.encepado().num_barras_superiores;
            dy = dlg.encepado().diametro_armadura_superior_mm;
        } else {
            nx = dlg.viga().seccion_armado.num_barras_sup;
            dx = dlg.viga().seccion_armado.diametro_sup_mm;
            ny = dlg.viga().seccion_armado.num_barras_inf;
            dy = dlg.viga().seccion_armado.diametro_inf_mm;
        }

        DrawTextUtf8(hdc, {grp_arm.x + 14, grp_arm.y + 34, 160, 22}, "Nº Barras X / Sup:", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_arm.x + 175, grp_arm.y + 33, 80, 22}, GuiEditField::CimNumBarrasX,
                           std::to_string(nx), "EDIT_CIM_NX");
        DrawTextUtf8(hdc, {grp_arm.x + 280, grp_arm.y + 34, 160, 22}, "Diámetro X / Sup (mm):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_arm.x + 445, grp_arm.y + 33, 80, 22}, GuiEditField::CimDiametroXMm,
                           FormatDoubleCompact(dx, 0), "EDIT_CIM_DX");

        DrawTextUtf8(hdc, {grp_arm.x + 14, grp_arm.y + 70, 160, 22}, "Nº Barras Y / Inf:", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_arm.x + 175, grp_arm.y + 69, 80, 22}, GuiEditField::CimNumBarrasY,
                           std::to_string(ny), "EDIT_CIM_NY");
        DrawTextUtf8(hdc, {grp_arm.x + 280, grp_arm.y + 70, 160, 22}, "Diámetro Y / Inf (mm):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_arm.x + 445, grp_arm.y + 69, 80, 22}, GuiEditField::CimDiametroYMm,
                           FormatDoubleCompact(dy, 0), "EDIT_CIM_DY");

        RectPx grp_chk{mx + 14, my + 378, mw - 28, 110};
        draw_cype_group_box(grp_chk, "3. Comprobación ELU/ELS y Dimensionamiento en Vivo (FoundationEngine)");
        draw_cype_button({grp_chk.x + 12,  grp_chk.y + 28, 180, 26}, "Comprobar en vivo",  "CIM_BTN_CHECK_LIVE");
        draw_cype_button({grp_chk.x + 204, grp_chk.y + 28, 195, 26}, "Dimensionar óptimo", "CIM_BTN_DESIGN_LIVE");
        DrawTextUtf8(hdc, {grp_chk.x + 12, grp_chk.y + 66, grp_chk.width - 24, 24},
                     dlg.diagnostico_en_vivo(),
                     dlg.cumple_actual() ? RgbColor{15, 118, 60} : RgbColor{195, 28, 28},
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);

        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar",  "CIM_CONFIRM_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    } else if (ctx->app->active_modal_dialog() == ActiveModalDialog::EdicionPlacaAnclaje) {
        // ====================================================================
        // Fase 14 (A-039): Diálogo Modal Interactivo de Edición de Placas de Anclaje
        // ====================================================================
        const auto& dlg = ctx->app->dlg_edicion_placa_anclaje();
        const auto& pl = dlg.placa();
        const int mw = DialogoEdicionPlacaAnclaje::kWidthPx;
        const int mh = DialogoEdicionPlacaAnclaje::kHeightPx;
        const int mx = std::max(40, (win_w - mw) / 2);
        const int my = std::max(36, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, "Edición y Comprobación de Placa de Anclaje — Nudo N" + std::to_string(pl.nudo_id) + " (placancl.dll)");
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        const RgbColor txt_dark{20, 22, 26};
        RectPx grp_pl{mx + 14, my + 36, mw - 28, 128};
        draw_cype_group_box(grp_pl, "1. Dimensiones de la Placa Base, Espesor y Rigidizadores");

        DrawTextUtf8(hdc, {grp_pl.x + 14, grp_pl.y + 32, 125, 22}, "Ancho Lx (mm):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_pl.x + 140, grp_pl.y + 31, 85, 22}, GuiEditField::PlacaAnchoXMm,
                           FormatDoubleCompact(pl.ancho_lx_mm, 0), "EDIT_PA_LX");

        DrawTextUtf8(hdc, {grp_pl.x + 245, grp_pl.y + 32, 125, 22}, "Largo Ly (mm):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_pl.x + 370, grp_pl.y + 31, 85, 22}, GuiEditField::PlacaLargoYMm,
                           FormatDoubleCompact(pl.largo_ly_mm, 0), "EDIT_PA_LY");

        DrawTextUtf8(hdc, {grp_pl.x + 475, grp_pl.y + 32, 115, 22}, "Espesor e (mm):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_pl.x + 592, grp_pl.y + 31, 80, 22}, GuiEditField::PlacaEspesorMm,
                           FormatDoubleCompact(pl.espesor_e_mm, 0), "EDIT_PA_ESP");

        draw_cype_checkbox({grp_pl.x + 14, grp_pl.y + 72, 260, 20},
                           dlg.tiene_rigidizadores(), "Disponer rigidizadores de placa", "PA_TOGGLE_RIGIDIZADORES");
        draw_cype_button({grp_pl.x + 295, grp_pl.y + 70, 90, 24}, "S235", "PA_ACERO_S235", pl.acero_placa == "S235");
        draw_cype_button({grp_pl.x + 392, grp_pl.y + 70, 90, 24}, "S275", "PA_ACERO_S275", pl.acero_placa == "S275");
        draw_cype_button({grp_pl.x + 489, grp_pl.y + 70, 90, 24}, "S355", "PA_ACERO_S355", pl.acero_placa == "S355");

        RectPx grp_per{mx + 14, my + 174, mw - 28, 148};
        draw_cype_group_box(grp_per, "2. Pernos de Anclaje y Soldaduras Perfil-Placa");

        DrawTextUtf8(hdc, {grp_per.x + 14, grp_per.y + 34, 120, 22}, "Nº de pernos:", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_per.x + 135, grp_per.y + 33, 75, 22}, GuiEditField::PlacaNumPernos,
                           std::to_string(dlg.num_pernos_edicion()), "EDIT_PA_NPERNOS");

        DrawTextUtf8(hdc, {grp_per.x + 230, grp_per.y + 34, 135, 22}, "Diámetro M (mm):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_per.x + 365, grp_per.y + 33, 75, 22}, GuiEditField::PlacaDiamPernoMm,
                           FormatDoubleCompact(dlg.diametro_perno_mm(), 0), "EDIT_PA_DPERNO");

        DrawTextUtf8(hdc, {grp_per.x + 455, grp_per.y + 34, 140, 22}, "Long. anclaje (mm):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_per.x + 595, grp_per.y + 33, 80, 22}, GuiEditField::PlacaLongPernoMm,
                           FormatDoubleCompact(dlg.longitud_perno_mm(), 0), "EDIT_PA_LPERNO");

        DrawTextUtf8(hdc, {grp_per.x + 14, grp_per.y + 78, 190, 22}, "Garganta soldadura alas (mm):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_per.x + 210, grp_per.y + 77, 80, 22}, GuiEditField::PlacaSoldAlasMm,
                           FormatDoubleCompact(pl.garganta_soldadura_alas_mm, 1), "EDIT_PA_SOLD_ALAS");

        DrawTextUtf8(hdc, {grp_per.x + 320, grp_per.y + 78, 195, 22}, "Garganta soldadura alma (mm):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_per.x + 520, grp_per.y + 77, 80, 22}, GuiEditField::PlacaSoldAlmaMm,
                           FormatDoubleCompact(pl.garganta_soldadura_alma_mm, 1), "EDIT_PA_SOLD_ALMA");

        RectPx grp_res{mx + 14, my + 332, mw - 28, 144};
        draw_cype_group_box(grp_res, "3. Comprobación y Dimensionamiento en Vivo (ConnectionsEngine)");
        draw_cype_button({grp_res.x + 12,  grp_res.y + 28, 185, 26}, "Comprobar placa",   "PA_BTN_CHECK_LIVE");
        draw_cype_button({grp_res.x + 208, grp_res.y + 28, 195, 26}, "Dimensionar placa", "PA_BTN_DESIGN_LIVE");
        DrawTextUtf8(hdc, {grp_res.x + 12, grp_res.y + 66, grp_res.width - 24, 22},
                     dlg.diagnostico_en_vivo(),
                     pl.ultima_comprobacion.cumple_global ? RgbColor{15, 118, 60} : RgbColor{195, 28, 28},
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);

        std::ostringstream pa_det;
        pa_det << std::fixed << std::setprecision(2)
               << "σ_horm = " << pl.ultima_comprobacion.tension_max_hormigon_mpa << " MPa | "
               << "σ_VM,placa = " << pl.ultima_comprobacion.tension_von_mises_placa_mpa << " MPa | "
               << "N_t,perno = " << pl.ultima_comprobacion.traccion_max_perno_kn << " kN | "
               << "Peso total = " << pl.ultima_comprobacion.peso_total_conjunto_kg << " kg";
        DrawTextUtf8(hdc, {grp_res.x + 12, grp_res.y + 94, grp_res.width - 24, 20},
                     pa_det.str(), txt_dark, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);

        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar",  "PA_CONFIRM_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    } else if (ctx->app->active_modal_dialog() == ActiveModalDialog::ExportacionFichero) {
        // ====================================================================
        // Fase 14 (A-039): Diálogo Modal y Selector Nativo GetSaveFileNameW
        // ====================================================================
        const auto& dlg = ctx->app->dlg_exportacion_fichero();
        const int mw = DialogoExportacionFichero::kWidthPx;
        const int mh = DialogoExportacionFichero::kHeightPx;
        const int mx = std::max(40, (win_w - mw) / 2);
        const int my = std::max(36, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, "Exportación de Listados, Planos y Modelos BIM a Disco (GetSaveFileNameW)");
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        const RgbColor txt_dark{20, 22, 26};
        RectPx grp_cat{mx + 14, my + 36, mw - 28, 72};
        draw_cype_group_box(grp_cat, "1. Categoría de Exportación");
        draw_cype_button({grp_cat.x + 12,  grp_cat.y + 28, 215, 26}, "Listados de Obra", "EXP_CAT_LISTADOS",
                         dlg.categoria() == CategoriaExportacionFichero::Listados);
        draw_cype_button({grp_cat.x + 238, grp_cat.y + 28, 215, 26}, "Planos 2D/3D (DXF/PDF)", "EXP_CAT_PLANOS",
                         dlg.categoria() == CategoriaExportacionFichero::Planos);
        draw_cype_button({grp_cat.x + 464, grp_cat.y + 28, 215, 26}, "Modelos BIM / Fabricación", "EXP_CAT_BIM",
                         dlg.categoria() == CategoriaExportacionFichero::ModeloBim);

        RectPx grp_fmt{mx + 14, my + 118, mw - 28, 126};
        draw_cype_group_box(grp_fmt, "2. Formato de Salida");
        DrawTextUtf8(hdc, {grp_fmt.x + 14, grp_fmt.y + 34, 140, 22}, "Formato seleccionado:", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_combo({grp_fmt.x + 160, grp_fmt.y + 33, 510, 24},
                        GuiDropdownId::ExportFormatoFichero,
                        std::string(DialogoExportacionFichero::nombre_formato(dlg.formato())),
                        "DD_OPEN_EXP_FORMATO");

        DrawTextUtf8(hdc, {grp_fmt.x + 14, grp_fmt.y + 76, 160, 22}, "Escala de plano 1:", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_fmt.x + 175, grp_fmt.y + 75, 90, 22}, GuiEditField::ExportEscalaPlano,
                           FormatDoubleCompact(dlg.escala_plano(), 0), "EDIT_EXP_ESCALA");

        RectPx grp_path{mx + 14, my + 254, mw - 28, 148};
        draw_cype_group_box(grp_path, "3. Ruta de Destino en Disco Real");
        draw_cype_edit_box({grp_path.x + 14, grp_path.y + 32, grp_path.width - 170, 24},
                           GuiEditField::ExportRutaFichero, dlg.ruta_fichero_salida(), "EDIT_EXP_PATH");
        draw_cype_button({grp_path.x + grp_path.width - 148, grp_path.y + 32, 134, 24},
                         "Guardar como...", "BTN_EXP_SAVE_AS", true);

        if (!dlg.ultimo_mensaje_estado().empty()) {
            DrawTextUtf8(hdc, {grp_path.x + 14, grp_path.y + 76, grp_path.width - 28, 44},
                         dlg.ultimo_mensaje_estado(),
                         (dlg.ultimos_bytes_escritos() > 0) ? RgbColor{15, 118, 60} : RgbColor{195, 28, 28},
                         DT_LEFT | DT_TOP | DT_WORDBREAK, ctx->font_bold);
        }

        draw_cype_button({mx + mw - 216, my + mh - 36, 108, 24}, "Exportar", "EXP_CONFIRM_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24},  "Cancelar", "MODAL_CANCEL");
    } else if (ctx->app->active_modal_dialog() == ActiveModalDialog::EditorPilarHormigon) {
        // ====================================================================
        // Fase 15 (A-040): Diálogo Modal Interactivo del Editor Avanzado de Pilares H.A.
        // (`pilares_armaduras` — Diagrama N-My-Mz / Contorno de Bresler + Edición de Armaduras)
        // ====================================================================
        auto& dlg = ctx->app->dlg_editor_pilar_hormigon();
        const auto& tr = dlg.tramo_activo();
        const auto& arm = dlg.armado_activo();
        const auto& res = dlg.resumen_tramo();
        const int mw = DialogoEditorPilarHormigon::kWidthPx;
        const int mh = std::min(DialogoEditorPilarHormigon::kHeightPx, win_h - 36);
        const int mx = std::max(20, (win_w - mw) / 2);
        const int my = std::max(20, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, "Editor Avanzado de Pilares de Hormigón Armado — " +
                                 dlg.pilar_draft().referencia + " (pilares.dll / visesfpil.dll / comphorm.dll)");
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        const RgbColor txt_dark{20, 22, 26};
        const int left_x = mx + 12;
        const int left_w = 450;
        const int right_x = mx + 472;
        const int right_w = mw - 484;

        // 1. Selección de Pilar/Tramo, Geometría y Bloqueo de Armadura
        RectPx grp_geo{left_x, my + 36, left_w, 128};
        draw_cype_group_box(grp_geo, "1. Selección de Pilar / Tramo, Dimensiones y Bloqueo");

        draw_cype_button({left_x + 12,  grp_geo.y + 24, 90, 22}, "< Pilar Ant.", "PIL_PREV");
        draw_cype_button({left_x + 108, grp_geo.y + 24, 90, 22}, "Pilar Sig. >", "PIL_NEXT");
        draw_cype_checkbox({left_x + 212, grp_geo.y + 24, 226, 22}, dlg.bloqueado_armado(),
                           "Bloquear armadura del pilar", "PIL_TOGGLE_LOCK");

        DrawTextUtf8(hdc, {left_x + 12, grp_geo.y + 58, 120, 22}, "Ancho bx (m):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({left_x + 135, grp_geo.y + 57, 74, 22}, GuiEditField::PilarAnchoXM,
                           FormatDoubleCompact(tr.ancho_x_m, 2), "EDIT_PIL_BX");
        DrawTextUtf8(hdc, {left_x + 225, grp_geo.y + 58, 120, 22}, "Ancho by (m):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({left_x + 348, grp_geo.y + 57, 74, 22}, GuiEditField::PilarAnchoYM,
                           FormatDoubleCompact(tr.ancho_y_m, 2), "EDIT_PIL_BY");

        DrawTextUtf8(hdc, {left_x + 12, grp_geo.y + 92, left_w - 24, 20},
                     "Cota tramo: " + FormatDoubleCompact(tr.cota_inf_m, 2) + " -> " +
                     FormatDoubleCompact(tr.cota_sup_m, 2) + " m | Hormigón: " + tr.hormigon +
                     " | Acero: " + tr.acero_barras,
                     {60, 68, 82}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);

        // 2. Armadura Longitudinal (Esquinas y Caras X, Y)
        RectPx grp_long{left_x, my + 172, left_w, 138};
        draw_cype_group_box(grp_long, "2. Armadura Longitudinal (Esquinas y Caras X / Y)");

        DrawTextUtf8(hdc, {left_x + 12, grp_long.y + 28, 130, 22}, "Barras esquinas (Nº):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({left_x + 150, grp_long.y + 27, 62, 22}, GuiEditField::PilarNumEsquinas,
                           std::to_string(arm.num_barras_esquina), "EDIT_PIL_NESQ");
        DrawTextUtf8(hdc, {left_x + 230, grp_long.y + 28, 125, 22}, "Diámetro Ø (mm):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({left_x + 360, grp_long.y + 27, 62, 22}, GuiEditField::PilarDiamEsquinaMm,
                           std::to_string(arm.diametro_esquina_mm), "EDIT_PIL_DESQ");

        DrawTextUtf8(hdc, {left_x + 12, grp_long.y + 62, 130, 22}, "Caras X (Nº/cara):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({left_x + 150, grp_long.y + 61, 62, 22}, GuiEditField::PilarNumCaraX,
                           std::to_string(arm.num_barras_cara_x), "EDIT_PIL_NCX");
        DrawTextUtf8(hdc, {left_x + 230, grp_long.y + 62, 125, 22}, "Diámetro ØX (mm):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({left_x + 360, grp_long.y + 61, 62, 22}, GuiEditField::PilarDiamCaraXMm,
                           std::to_string(arm.diametro_cara_x_mm), "EDIT_PIL_DCX");

        DrawTextUtf8(hdc, {left_x + 12, grp_long.y + 96, 130, 22}, "Caras Y (Nº/cara):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({left_x + 150, grp_long.y + 95, 62, 22}, GuiEditField::PilarNumCaraY,
                           std::to_string(arm.num_barras_cara_y), "EDIT_PIL_NCY");
        DrawTextUtf8(hdc, {left_x + 230, grp_long.y + 96, 125, 22}, "Diámetro ØY (mm):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({left_x + 360, grp_long.y + 95, 62, 22}, GuiEditField::PilarDiamCaraYMm,
                           std::to_string(arm.diametro_cara_y_mm), "EDIT_PIL_DCY");

        // 3. Armadura Transversal (Estribos) y Botones de Recálculo en Vivo
        RectPx grp_est{left_x, my + 318, left_w, 126};
        draw_cype_group_box(grp_est, "3. Armadura Transversal (Estribos) y Recálculo en Vivo");

        DrawTextUtf8(hdc, {left_x + 12, grp_est.y + 28, 120, 22}, "Ø Estribo (mm):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({left_x + 132, grp_est.y + 27, 56, 22}, GuiEditField::PilarDiamEstriboMm,
                           std::to_string(arm.diametro_estribo_mm), "EDIT_PIL_DEST");
        DrawTextUtf8(hdc, {left_x + 200, grp_est.y + 28, 140, 22}, "Sep. central (cm):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({left_x + 344, grp_est.y + 27, 68, 22}, GuiEditField::PilarSepCentralCm,
                           FormatDoubleCompact(arm.separacion_zona_central_cm, 1), "EDIT_PIL_SEPC");

        DrawTextUtf8(hdc, {left_x + 12, grp_est.y + 62, 165, 22}, "Sep. zona crítica (cm):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({left_x + 180, grp_est.y + 61, 64, 22}, GuiEditField::PilarSepCriticaCm,
                           FormatDoubleCompact(arm.separacion_zona_critica_cm, 1), "EDIT_PIL_SEPCRIT");
        draw_cype_button({left_x + 258, grp_est.y + 60, 88, 24}, "Comprobar",   "PIL_BTN_CHECK_LIVE");
        draw_cype_button({left_x + 352, grp_est.y + 60, 88, 24}, "Rearmar",     "PIL_BTN_DESIGN_LIVE", true);

        DrawTextUtf8(hdc, {left_x + 12, my + 452, left_w, 86},
                     dlg.diagnostico_en_vivo(),
                     res.cumple_tramo ? RgbColor{15, 118, 60} : RgbColor{195, 28, 28},
                     DT_LEFT | DT_TOP | DT_WORDBREAK, ctx->font_bold);

        // 4. Panel Gráfico Derecho: Diagrama de Interacción N - My y Contorno de Bresler (My - Mz)
        RectPx grp_plot{right_x, my + 36, right_w, mh - 84};
        draw_cype_group_box(grp_plot, "Diagrama de Interacción N-My-Mz y Contorno de Bresler");

        // 4.1 Gráfica Superior: Curva de Interacción N - My
        RectPx plot_nm{right_x + 10, my + 60, right_w - 20, 225};
        FillRectColor(hdc, plot_nm, {15, 23, 42});
        DrawBorderRect(hdc, plot_nm, {100, 116, 139});
        DrawTextUtf8(hdc, {plot_nm.x + 8, plot_nm.y + 4, plot_nm.width - 16, 18},
                     "Curva de Interacción Última N_Rd (kN) vs. M_y,Rd (kN·m)",
                     {226, 232, 240}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);

        const int ox_nm = plot_nm.x + 38;
        const int oy_nm = plot_nm.y + plot_nm.height - 28;
        const int pw_nm = plot_nm.width - 54;
        const int ph_nm = plot_nm.height - 54;

        double max_n_rd = 500.0;
        double min_n_rd = -200.0;
        double max_m_rd = 50.0;
        for (const auto& pt : res.curva_interaccion_n_my) {
            max_n_rd = std::max(max_n_rd, pt.axil_resistente_n_rd_kn);
            min_n_rd = std::min(min_n_rd, pt.axil_resistente_n_rd_kn);
            max_m_rd = std::max(max_m_rd, std::abs(pt.momento_resistente_my_rd_knm));
        }
        max_m_rd = std::max(max_m_rd, std::abs(res.combinacion_pesima.my_ed_amplificado_knm) * 1.15);

        HPEN pen_axis = CreatePen(PS_SOLID, 1, RGB(100, 116, 139));
        HGDIOBJ old_p = SelectObject(hdc, pen_axis);
        MoveToEx(hdc, ox_nm, plot_nm.y + 24, nullptr);
        LineTo(hdc, ox_nm, oy_nm);
        MoveToEx(hdc, ox_nm, oy_nm, nullptr);
        LineTo(hdc, ox_nm + pw_nm, oy_nm);

        if (!res.curva_interaccion_n_my.empty()) {
            HPEN pen_curve = CreatePen(PS_SOLID, 2, RGB(56, 189, 248));
            SelectObject(hdc, pen_curve);
            const double span_n = std::max(1.0, max_n_rd - min_n_rd);
            for (std::size_t i = 0; i < res.curva_interaccion_n_my.size(); ++i) {
                const auto& pt = res.curva_interaccion_n_my[i];
                const int px = ox_nm + static_cast<int>((std::abs(pt.momento_resistente_my_rd_knm) / max_m_rd) * pw_nm);
                const int py = oy_nm - static_cast<int>(((pt.axil_resistente_n_rd_kn - min_n_rd) / span_n) * ph_nm);
                if (i == 0) MoveToEx(hdc, px, py, nullptr);
                else LineTo(hdc, px, py);
            }
            // Punto solicitante pésimo (N_Ed, My_Ed amplificado por 2.º orden e2)
            const int sx_ed = ox_nm + static_cast<int>(std::clamp(std::abs(res.combinacion_pesima.my_ed_amplificado_knm) / max_m_rd, 0.0, 1.0) * pw_nm);
            const int sy_ed = oy_nm - static_cast<int>(std::clamp((res.combinacion_pesima.ned_compresion_kn - min_n_rd) / span_n, 0.0, 1.0) * ph_nm);
            FillRectColor(hdc, {sx_ed - 4, sy_ed - 4, 8, 8}, res.cumple_tramo ? RgbColor{34, 197, 94} : RgbColor{239, 68, 68});
            SelectObject(hdc, pen_axis);
            DeleteObject(pen_curve);
        }

        // 4.2 Gráfica Inferior: Contorno Biaxial de Bresler (My vs Mz) + Sección Armada
        RectPx plot_br{right_x + 10, my + 294, right_w - 20, 212};
        FillRectColor(hdc, plot_br, {15, 23, 42});
        DrawBorderRect(hdc, plot_br, {100, 116, 139});
        DrawTextUtf8(hdc, {plot_br.x + 8, plot_br.y + 4, plot_br.width - 16, 18},
                     "Contorno Biaxial de Bresler (My_Rd vs. Mz_Rd) y Despiece de Sección",
                     {226, 232, 240}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);

        const int cx_br = plot_br.x + plot_br.width / 2;
        const int cy_br = plot_br.y + plot_br.height / 2 + 8;
        const int rad_br = std::min(plot_br.width, plot_br.height) / 2 - 26;
        MoveToEx(hdc, cx_br - rad_br - 10, cy_br, nullptr);
        LineTo(hdc, cx_br + rad_br + 10, cy_br);
        MoveToEx(hdc, cx_br, cy_br - rad_br - 10, nullptr);
        LineTo(hdc, cx_br, cy_br + rad_br + 10);

        const auto& bres = dlg.contorno_bresler_activo();
        if (!bres.empty()) {
            double max_bm = 20.0;
            for (const auto& bp : bres) {
                max_bm = std::max({max_bm, std::abs(bp.my_rd_knm), std::abs(bp.mz_rd_knm)});
            }
            HPEN pen_br = CreatePen(PS_SOLID, 2, RGB(74, 222, 128));
            SelectObject(hdc, pen_br);
            for (std::size_t i = 0; i < bres.size(); ++i) {
                const int px = cx_br + static_cast<int>((bres[i].my_rd_knm / max_bm) * rad_br);
                const int py = cy_br - static_cast<int>((bres[i].mz_rd_knm / max_bm) * rad_br);
                if (i == 0) MoveToEx(hdc, px, py, nullptr);
                else LineTo(hdc, px, py);
            }
            SelectObject(hdc, pen_axis);
            DeleteObject(pen_br);
        }
        SelectObject(hdc, old_p);
        DeleteObject(pen_axis);

        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar",  "PIL_CONFIRM_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    } else if (ctx->app->active_modal_dialog() == ActiveModalDialog::EditorVigaPorticoHormigon) {
        // ====================================================================
        // Fase 15 (A-040): Diálogo Modal Interactivo del Editor Avanzado de Vigas / Pórticos H.A.
        // (`pv_ed_editar_todos_portico` — Gráfica As,nec(x) vs As,disp(x), Fisuración wk y Branson)
        // ====================================================================
        auto& dlg = ctx->app->dlg_editor_viga_hormigon();
        const auto& v = dlg.vano_activo();
        const auto& arm = dlg.armado_activo();
        const auto& res = dlg.resumen_vano();
        const int mw = DialogoEditorVigaPorticoHormigon::kWidthPx;
        const int mh = std::min(DialogoEditorVigaPorticoHormigon::kHeightPx, win_h - 36);
        const int mx = std::max(20, (win_w - mw) / 2);
        const int my = std::max(20, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, "Editor Avanzado de Vigas y Pórticos de Hormigón Armado — " +
                                 dlg.portico_draft().referencia + " / " + v.referencia +
                                 " (porvigas.dll / seccviga.dll / comphorm.dll)");
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        const RgbColor txt_dark{20, 22, 26};
        const int left_x = mx + 12;
        const int left_w = 450;
        const int right_x = mx + 472;
        const int right_w = mw - 484;

        // 1. Sección Transversal y Armadura de Montaje Superior/Inferior
        RectPx grp_sec{left_x, my + 36, left_w, 134};
        draw_cype_group_box(grp_sec, "1. Sección de Viga (b x h), Bloqueo y Armadura de Montaje");

        DrawTextUtf8(hdc, {left_x + 12, grp_sec.y + 26, 105, 22}, "Ancho b (m):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({left_x + 118, grp_sec.y + 25, 64, 22}, GuiEditField::VigaAnchoBM,
                           FormatDoubleCompact(v.ancho_alma_b_m, 2), "EDIT_VIG_B");
        DrawTextUtf8(hdc, {left_x + 194, grp_sec.y + 26, 105, 22}, "Canto h (m):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({left_x + 300, grp_sec.y + 25, 64, 22}, GuiEditField::VigaCantoHM,
                           FormatDoubleCompact(v.canto_total_h_m, 2), "EDIT_VIG_H");

        DrawTextUtf8(hdc, {left_x + 12, grp_sec.y + 60, 130, 22}, "Montaje Sup. (Nº/Ø):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({left_x + 148, grp_sec.y + 59, 46, 22}, GuiEditField::VigaNumMontajeSup,
                           std::to_string(arm.num_montaje_sup), "EDIT_VIG_NMSUP");
        draw_cype_edit_box({left_x + 198, grp_sec.y + 59, 52, 22}, GuiEditField::VigaDiamMontajeSupMm,
                           std::to_string(arm.diametro_montaje_sup_mm), "EDIT_VIG_DMSUP");

        DrawTextUtf8(hdc, {left_x + 258, grp_sec.y + 60, 82, 22}, "Mont. Inf.:", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({left_x + 340, grp_sec.y + 59, 46, 22}, GuiEditField::VigaNumMontajeInf,
                           std::to_string(arm.num_montaje_inf), "EDIT_VIG_NMINF");
        draw_cype_edit_box({left_x + 390, grp_sec.y + 59, 50, 22}, GuiEditField::VigaDiamMontajeInfMm,
                           std::to_string(arm.diametro_montaje_inf_mm), "EDIT_VIG_DMINF");

        draw_cype_checkbox({left_x + 12, grp_sec.y + 96, 260, 20}, dlg.bloqueado_armado(),
                           "Bloquear armado del pórtico", "VIG_TOGGLE_LOCK");

        // 2. Refuerzos Negativos (Apoyos Izq/Der), Positivos (Vano) y Armadura de Piel
        RectPx grp_ref{left_x, my + 178, left_w, 136};
        draw_cype_group_box(grp_ref, "2. Refuerzos Negativos, Positivos en Vano y Armadura de Piel");

        DrawTextUtf8(hdc, {left_x + 12, grp_ref.y + 28, 135, 22}, "Ref. Sup. Izq (Nº/Ø):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({left_x + 148, grp_ref.y + 27, 46, 22}, GuiEditField::VigaNumRefSupIzq,
                           std::to_string(arm.num_ref_sup_izq), "EDIT_VIG_NRIZQ");
        draw_cype_edit_box({left_x + 198, grp_ref.y + 27, 52, 22}, GuiEditField::VigaDiamRefSupIzqMm,
                           std::to_string(arm.diametro_ref_sup_izq_mm), "EDIT_VIG_DRIZQ");

        DrawTextUtf8(hdc, {left_x + 258, grp_ref.y + 28, 82, 22}, "Ref. Der.:", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({left_x + 340, grp_ref.y + 27, 46, 22}, GuiEditField::VigaNumRefSupDer,
                           std::to_string(arm.num_ref_sup_der), "EDIT_VIG_NRDER");
        draw_cype_edit_box({left_x + 390, grp_ref.y + 27, 50, 22}, GuiEditField::VigaDiamRefSupDerMm,
                           std::to_string(arm.diametro_ref_sup_der_mm), "EDIT_VIG_DRDER");

        DrawTextUtf8(hdc, {left_x + 12, grp_ref.y + 62, 135, 22}, "Ref. Inf. Vano (Nº/Ø):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({left_x + 148, grp_ref.y + 61, 46, 22}, GuiEditField::VigaNumRefInfVano,
                           std::to_string(arm.num_ref_inf_vano), "EDIT_VIG_NRVANO");
        draw_cype_edit_box({left_x + 198, grp_ref.y + 61, 52, 22}, GuiEditField::VigaDiamRefInfVanoMm,
                           std::to_string(arm.diametro_ref_inf_vano_mm), "EDIT_VIG_DRVANO");

        DrawTextUtf8(hdc, {left_x + 258, grp_ref.y + 62, 82, 22}, "Piel/cara:", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({left_x + 340, grp_ref.y + 61, 46, 22}, GuiEditField::VigaNumPielCara,
                           std::to_string(arm.num_barras_piel_por_cara), "EDIT_VIG_NPIEL");
        draw_cype_edit_box({left_x + 390, grp_ref.y + 61, 50, 22}, GuiEditField::VigaDiamPielMm,
                           std::to_string(arm.diametro_piel_mm), "EDIT_VIG_DPIEL");

        // 3. Estribos, Fisuración wk y Flecha de Branson
        RectPx grp_est{left_x, my + 322, left_w, 122};
        draw_cype_group_box(grp_est, "3. Estribos, Fisuración wk y Flecha Diferida de Branson");

        DrawTextUtf8(hdc, {left_x + 12, grp_est.y + 28, 110, 22}, "Ø Estribo (mm):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({left_x + 124, grp_est.y + 27, 52, 22}, GuiEditField::VigaDiamEstriboMm,
                           std::to_string(arm.diametro_estribo_mm), "EDIT_VIG_DEST");
        DrawTextUtf8(hdc, {left_x + 186, grp_est.y + 28, 110, 22}, "Sep. extr. (cm):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({left_x + 298, grp_est.y + 27, 54, 22}, GuiEditField::VigaSepExtremosCm,
                           FormatDoubleCompact(arm.sep_extremo_izq_cm, 1), "EDIT_VIG_SEPE");
        draw_cype_edit_box({left_x + 360, grp_est.y + 27, 54, 22}, GuiEditField::VigaSepCentralCm,
                           FormatDoubleCompact(arm.sep_central_cm, 1), "EDIT_VIG_SEPC");

        draw_cype_button({left_x + 12,  grp_est.y + 66, 195, 26}, "Comprobar vano (wk / Branson)", "VIG_BTN_CHECK_LIVE");
        draw_cype_button({left_x + 220, grp_est.y + 66, 210, 26}, "Dimensionar pórtico H.A.",      "VIG_BTN_DESIGN_LIVE", true);

        DrawTextUtf8(hdc, {left_x + 12, my + 452, left_w, 94},
                     dlg.diagnostico_en_vivo(),
                     res.cumple_vano ? RgbColor{15, 118, 60} : RgbColor{195, 28, 28},
                     DT_LEFT | DT_TOP | DT_WORDBREAK, ctx->font_bold);

        // 4. Panel Gráfico Derecho: Gráfica As,nec(x) vs. As,disp(x) Superior e Inferior
        RectPx grp_plot{right_x, my + 36, right_w, mh - 84};
        draw_cype_group_box(grp_plot, "Gráficas de Armadura Necesaria As,nec(x) vs. Dispuesta As,disp(x)");

        RectPx plot_as{right_x + 10, my + 62, right_w - 20, mh - 140};
        FillRectColor(hdc, plot_as, {15, 23, 42});
        DrawBorderRect(hdc, plot_as, {100, 116, 139});
        DrawTextUtf8(hdc, {plot_as.x + 8, plot_as.y + 4, plot_as.width - 16, 18},
                     "Rojo: As,nec(x) (cm²) | Verde: As,disp(x) efectiva con anclaje (Arriba: Sup. / Abajo: Inf.)",
                     {226, 232, 240}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);

        const int ox_as = plot_as.x + 28;
        const int mid_y = plot_as.y + plot_as.height / 2 + 8;
        const int pw_as = plot_as.width - 48;
        const int half_h = (plot_as.height - 56) / 2;

        double max_as = 10.0;
        for (const auto& pt : res.puntos_grafica) {
            max_as = std::max({max_as,
                               pt.as_sup_necesaria_cm2,
                               pt.as_sup_dispuesta_efectiva_cm2,
                               pt.as_inf_necesaria_cm2,
                               pt.as_inf_dispuesta_efectiva_cm2});
        }

        HPEN pen_ax = CreatePen(PS_SOLID, 1, RGB(148, 163, 184));
        HGDIOBJ old_pa = SelectObject(hdc, pen_ax);
        MoveToEx(hdc, ox_as, mid_y, nullptr);
        LineTo(hdc, ox_as + pw_as, mid_y);

        if (!res.puntos_grafica.empty()) {
            HPEN pen_nec = CreatePen(PS_SOLID, 2, RGB(248, 113, 113));
            HPEN pen_disp = CreatePen(PS_SOLID, 2, RGB(74, 222, 128));

            // Curva superior necesaria (Rojo) y dispuesta (Verde)
            SelectObject(hdc, pen_nec);
            for (std::size_t i = 0; i < res.puntos_grafica.size(); ++i) {
                const auto& pt = res.puntos_grafica[i];
                const int px = ox_as + static_cast<int>(pt.x_rel * pw_as);
                const int py = mid_y - static_cast<int>((pt.as_sup_necesaria_cm2 / max_as) * half_h);
                if (i == 0) MoveToEx(hdc, px, py, nullptr);
                else LineTo(hdc, px, py);
            }
            SelectObject(hdc, pen_disp);
            for (std::size_t i = 0; i < res.puntos_grafica.size(); ++i) {
                const auto& pt = res.puntos_grafica[i];
                const int px = ox_as + static_cast<int>(pt.x_rel * pw_as);
                const int py = mid_y - static_cast<int>((pt.as_sup_dispuesta_efectiva_cm2 / max_as) * half_h);
                if (i == 0) MoveToEx(hdc, px, py, nullptr);
                else LineTo(hdc, px, py);
            }

            // Curva inferior necesaria (Rojo) y dispuesta (Verde)
            SelectObject(hdc, pen_nec);
            for (std::size_t i = 0; i < res.puntos_grafica.size(); ++i) {
                const auto& pt = res.puntos_grafica[i];
                const int px = ox_as + static_cast<int>(pt.x_rel * pw_as);
                const int py = mid_y + static_cast<int>((pt.as_inf_necesaria_cm2 / max_as) * half_h);
                if (i == 0) MoveToEx(hdc, px, py, nullptr);
                else LineTo(hdc, px, py);
            }
            SelectObject(hdc, pen_disp);
            for (std::size_t i = 0; i < res.puntos_grafica.size(); ++i) {
                const auto& pt = res.puntos_grafica[i];
                const int px = ox_as + static_cast<int>(pt.x_rel * pw_as);
                const int py = mid_y + static_cast<int>((pt.as_inf_dispuesta_efectiva_cm2 / max_as) * half_h);
                if (i == 0) MoveToEx(hdc, px, py, nullptr);
                else LineTo(hdc, px, py);
            }

            SelectObject(hdc, pen_ax);
            DeleteObject(pen_nec);
            DeleteObject(pen_disp);
        }
        SelectObject(hdc, old_pa);
        DeleteObject(pen_ax);

        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar",  "VIG_CONFIRM_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    } else if (ctx->app->active_modal_dialog() == ActiveModalDialog::EditorUnionMetalica) {
        // ====================================================================
        // Fase 15 (A-040): Diálogo Modal Interactivo del Editor de Uniones Soldadas y Atornilladas
        // (`ued_editar` — Chapa frontal, Tornillería M12..M36 8.8/10.9, Soldaduras, Curva M-phi y Despiece 3D)
        // ====================================================================
        auto& dlg = ctx->app->dlg_editor_union_metalica();
        const auto& u = dlg.union_actual();
        const auto& rig = dlg.rigidez_rotacional_activa();
        const int mw = DialogoEditorUnionMetalica::kWidthPx;
        const int mh = std::min(DialogoEditorUnionMetalica::kHeightPx, win_h - 36);
        const int mx = std::max(20, (win_w - mw) / 2);
        const int my = std::max(20, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, "Editor de Uniones Soldadas y Atornilladas — Unión " +
                                 u.referencia + " (Nudo N" + std::to_string(u.nudo_id) + ") (uniones.dll / unionbase.dll)");
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        const RgbColor txt_dark{20, 22, 26};
        const int left_x = mx + 12;
        const int left_w = 450;
        const int right_x = mx + 472;
        const int right_w = mw - 484;

        // 1. Tipología, Chapa Frontal y Cartela Inferior
        RectPx grp_ch{left_x, my + 36, left_w, 136};
        draw_cype_group_box(grp_ch, "1. Tipología de Unión, Chapa Frontal y Rigidizadores");

        draw_cype_button({left_x + 12,  grp_ch.y + 24, 130, 24}, "Unión Atornillada", "UNI_TIPO_ATORN", u.es_atornillada);
        draw_cype_button({left_x + 148, grp_ch.y + 24, 120, 24}, "Unión Soldada",     "UNI_TIPO_SOLD",  !u.es_atornillada);
        draw_cype_checkbox({left_x + 278, grp_ch.y + 25, 165, 22}, u.lleva_cartela_inferior,
                           "Con cartela inferior", "UNI_TOGGLE_CARTELA");

        DrawTextUtf8(hdc, {left_x + 12, grp_ch.y + 62, 95, 22}, "Ancho (mm):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({left_x + 106, grp_ch.y + 61, 60, 22}, GuiEditField::UnionChapaAnchoMm,
                           FormatDoubleCompact(dlg.chapa_ancho_mm(), 0), "EDIT_UNI_CH_W");
        DrawTextUtf8(hdc, {left_x + 174, grp_ch.y + 62, 85, 22}, "Alto (mm):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({left_x + 256, grp_ch.y + 61, 60, 22}, GuiEditField::UnionChapaAltoMm,
                           FormatDoubleCompact(dlg.chapa_alto_mm(), 0), "EDIT_UNI_CH_H");
        DrawTextUtf8(hdc, {left_x + 324, grp_ch.y + 62, 62, 22}, "e (mm):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({left_x + 382, grp_ch.y + 61, 56, 22}, GuiEditField::UnionChapaEspesorMm,
                           FormatDoubleCompact(dlg.chapa_espesor_mm(), 0), "EDIT_UNI_CH_E");

        draw_cype_checkbox({left_x + 12, grp_ch.y + 98, 240, 20}, dlg.bloqueada(),
                           "Bloquear dimensionamiento de unión", "UNI_TOGGLE_LOCK");

        // 2. Tornillería (M12..M36, Clase 8.8 / 10.9, Filas x Columnas) y Soldadura
        RectPx grp_tor{left_x, my + 180, left_w, 138};
        draw_cype_group_box(grp_tor, "2. Tornillería (M12..M36, Clase 8.8 / 10.9) y Garganta de Soldadura");

        DrawTextUtf8(hdc, {left_x + 12, grp_tor.y + 28, 92, 22}, "Diámetro:", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_combo({left_x + 106, grp_tor.y + 27, 90, 22}, GuiDropdownId::UnionDiametroTornillo,
                        dlg.diametro_tornillo(), "DD_OPEN_UNI_DIAM");

        draw_cype_button({left_x + 206, grp_tor.y + 26, 76, 24}, "Clase 8.8",  "UNI_CLASE_88",
                         dlg.clase_tornillo() == connections::ClaseAceroTornillo::Clase_8_8);
        draw_cype_button({left_x + 288, grp_tor.y + 26, 82, 24}, "Clase 10.9", "UNI_CLASE_109",
                         dlg.clase_tornillo() == connections::ClaseAceroTornillo::Clase_10_9);
        draw_cype_checkbox({left_x + 376, grp_tor.y + 27, 68, 22}, dlg.tornillos_pretensados(),
                           "HV", "UNI_TOGGLE_HV");

        DrawTextUtf8(hdc, {left_x + 12, grp_tor.y + 64, 92, 22}, "Nº Filas:", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({left_x + 106, grp_tor.y + 63, 56, 22}, GuiEditField::UnionFilasTornillos,
                           std::to_string(dlg.filas_tornillos()), "EDIT_UNI_FILAS");
        DrawTextUtf8(hdc, {left_x + 174, grp_tor.y + 64, 96, 22}, "Nº Columnas:", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({left_x + 272, grp_tor.y + 63, 56, 22}, GuiEditField::UnionColsTornillos,
                           std::to_string(dlg.columnas_tornillos()), "EDIT_UNI_COLS");

        DrawTextUtf8(hdc, {left_x + 12, grp_tor.y + 98, 210, 22}, "Garganta efectiva soldadura a (mm):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({left_x + 228, grp_tor.y + 97, 64, 22}, GuiEditField::UnionGargantaSoldMm,
                           FormatDoubleCompact(dlg.garganta_soldadura_mm(), 1), "EDIT_UNI_SOLD_A");

        // 3. Comprobación y Dimensionamiento en Vivo
        RectPx grp_act{left_x, my + 326, left_w, 114};
        draw_cype_group_box(grp_act, "3. Comprobación, Dimensionamiento y Rigidez Rotacional Sj");
        draw_cype_button({left_x + 12,  grp_act.y + 28, 195, 26}, "Comprobar unión (EC3/CTE)", "UNI_BTN_CHECK_LIVE");
        draw_cype_button({left_x + 220, grp_act.y + 28, 210, 26}, "Dimensionar unión en vivo", "UNI_BTN_DESIGN_LIVE", true);

        std::ostringstream rig_oss;
        rig_oss << std::fixed << std::setprecision(0)
                << "Sj,ini = " << rig.rigidez_inicial_sj_ini_knm_rad << " kN·m/rad | "
                << "Sj = " << rig.rigidez_secante_propuesta_sj_knm_rad << " kN·m/rad | "
                << "Mj,Rd = " << std::setprecision(1) << rig.momento_resistente_mj_rd_knm << " kN·m";
        DrawTextUtf8(hdc, {left_x + 12, grp_act.y + 68, left_w - 24, 22},
                     rig_oss.str(), {20, 65, 130}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);

        DrawTextUtf8(hdc, {left_x + 12, my + 448, left_w, 94},
                     dlg.diagnostico_en_vivo(),
                     u.cumple_global ? RgbColor{15, 118, 60} : RgbColor{195, 28, 28},
                     DT_LEFT | DT_TOP | DT_WORDBREAK, ctx->font_bold);

        // 4. Panel Gráfico Derecho: Curva Momento-Rotación M-phi y Previsualización 3D del Despiece
        RectPx grp_plot{right_x, my + 36, right_w, mh - 84};
        draw_cype_group_box(grp_plot, "Curva Momento-Rotación (M-φ) y Despiece 3D de la Unión");

        RectPx plot_mphi{right_x + 10, my + 60, right_w - 20, 220};
        FillRectColor(hdc, plot_mphi, {15, 23, 42});
        DrawBorderRect(hdc, plot_mphi, {100, 116, 139});
        DrawTextUtf8(hdc, {plot_mphi.x + 8, plot_mphi.y + 4, plot_mphi.width - 16, 18},
                     "Diagrama Momento-Rotación M (kN·m) vs. φ (mrad) — Rigidez Sj,ini / Sj",
                     {226, 232, 240}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);

        const int ox_mp = plot_mphi.x + 36;
        const int oy_mp = plot_mphi.y + plot_mphi.height - 26;
        const int pw_mp = plot_mphi.width - 54;
        const int ph_mp = plot_mphi.height - 52;

        HPEN pen_mp_ax = CreatePen(PS_SOLID, 1, RGB(148, 163, 184));
        HGDIOBJ old_mp = SelectObject(hdc, pen_mp_ax);
        MoveToEx(hdc, ox_mp, plot_mphi.y + 24, nullptr);
        LineTo(hdc, ox_mp, oy_mp);
        MoveToEx(hdc, ox_mp, oy_mp, nullptr);
        LineTo(hdc, ox_mp + pw_mp, oy_mp);

        if (!rig.curva_rotacion_mrad_momento_knm.empty()) {
            double max_phi = 25.0;
            double max_mom = std::max(40.0, rig.momento_resistente_mj_rd_knm * 1.15);
            for (const auto& kv : rig.curva_rotacion_mrad_momento_knm) {
                max_phi = std::max(max_phi, kv.first);
                max_mom = std::max(max_mom, kv.second);
            }
            HPEN pen_mp_c = CreatePen(PS_SOLID, 2, RGB(56, 189, 248));
            SelectObject(hdc, pen_mp_c);
            for (std::size_t i = 0; i < rig.curva_rotacion_mrad_momento_knm.size(); ++i) {
                const auto& kv = rig.curva_rotacion_mrad_momento_knm[i];
                const int px = ox_mp + static_cast<int>((kv.first / max_phi) * pw_mp);
                const int py = oy_mp - static_cast<int>((kv.second / max_mom) * ph_mp);
                if (i == 0) MoveToEx(hdc, px, py, nullptr);
                else LineTo(hdc, px, py);
            }
            SelectObject(hdc, pen_mp_ax);
            DeleteObject(pen_mp_c);
        }
        SelectObject(hdc, old_mp);
        DeleteObject(pen_mp_ax);

        // Vista esquemática de Chapa Frontal y Matriz de Tornillos
        RectPx plot_3d{right_x + 10, my + 288, right_w - 20, 210};
        FillRectColor(hdc, plot_3d, {30, 41, 59});
        DrawBorderRect(hdc, plot_3d, {100, 116, 139});
        DrawTextUtf8(hdc, {plot_3d.x + 8, plot_3d.y + 4, plot_3d.width - 16, 18},
                     "Despiece de Chapa Frontal, Tornillería y Cordones de Soldadura (" +
                     std::to_string(u.prismas_3d.size()) + " prismas 3D)",
                     {226, 232, 240}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);

        const int cx_pl = plot_3d.x + plot_3d.width / 2;
        const int cy_pl = plot_3d.y + plot_3d.height / 2 + 8;
        const int pl_w = std::clamp(static_cast<int>(dlg.chapa_ancho_mm() * 0.45), 60, 150);
        const int pl_h = std::clamp(static_cast<int>(dlg.chapa_alto_mm() * 0.34), 80, 155);
        RectPx plate_rc{cx_pl - pl_w / 2, cy_pl - pl_h / 2, pl_w, pl_h};
        FillRectColor(hdc, plate_rc, {71, 85, 105});
        DrawBorderRect(hdc, plate_rc, {248, 250, 252});

        if (u.es_atornillada) {
            const std::uint32_t nf = std::max<std::uint32_t>(1, dlg.filas_tornillos());
            const std::uint32_t nc = std::max<std::uint32_t>(1, dlg.columnas_tornillos());
            for (std::uint32_t r_i = 0; r_i < nf; ++r_i) {
                for (std::uint32_t c_i = 0; c_i < nc; ++c_i) {
                    const double fx = (nc == 1) ? 0.5 : (0.22 + 0.56 * static_cast<double>(c_i) / static_cast<double>(nc - 1));
                    const double fy = (nf == 1) ? 0.5 : (0.18 + 0.64 * static_cast<double>(r_i) / static_cast<double>(nf - 1));
                    const int bx = plate_rc.x + static_cast<int>(fx * plate_rc.width);
                    const int by = plate_rc.y + static_cast<int>(fy * plate_rc.height);
                    FillRectColor(hdc, {bx - 4, by - 4, 8, 8}, {250, 204, 21});
                }
            }
        }

        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar",  "UNI_CONFIRM_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    } else if (ctx->app->active_modal_dialog() == ActiveModalDialog::GestionArchivosEd3) {
        // ====================================================================
        // Fase 15 (A-041): Diálogo Modal de Gestión de Archivos `.ed3`
        // (`Archivo_GestionArchivos`, `Archivo_Guardar`, `Archivo_GuardarComo`)
        // ====================================================================
        const auto& dlg = ctx->app->dlg_gestion_archivos_ed3();
        const int mw = DialogoGestionArchivosEd3::kWidthPx;
        const int mh = DialogoGestionArchivosEd3::kHeightPx;
        const int mx = std::max(40, (win_w - mw) / 2);
        const int my = std::max(40, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, "Gestión de Archivos de Proyecto CYPE 3D (*.ed3)");
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        const RgbColor txt_dark{20, 22, 26};
        RectPx grp_path{mx + 14, my + 36, mw - 28, 134};
        draw_cype_group_box(grp_path, "1. Fichero de Proyecto Activo (.ed3) y Descripción");

        DrawTextUtf8(hdc, {grp_path.x + 12, grp_path.y + 26, 130, 22}, "Ruta fichero (.ed3):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_path.x + 145, grp_path.y + 25, grp_path.width - 375, 24},
                           GuiEditField::Ed3RutaFichero, dlg.ruta_fichero_ed3(), "EDIT_ED3_PATH");
        draw_cype_button({grp_path.right() - 222, grp_path.y + 25, 102, 24}, "Abrir...",        "BTN_ED3_BROWSE_OPEN");
        draw_cype_button({grp_path.right() - 114, grp_path.y + 25, 102, 24}, "Guardar como...", "BTN_ED3_BROWSE_SAVE", true);

        DrawTextUtf8(hdc, {grp_path.x + 12, grp_path.y + 62, 130, 22}, "Descripción obra:", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_path.x + 145, grp_path.y + 61, grp_path.width - 157, 24},
                           GuiEditField::Ed3DescripcionObra, dlg.descripcion_obra(), "EDIT_ED3_DESC");

        if (!dlg.ultimo_mensaje_estado().empty()) {
            DrawTextUtf8(hdc, {grp_path.x + 12, grp_path.y + 94, grp_path.width - 24, 24},
                         dlg.ultimo_mensaje_estado(), {20, 65, 130},
                         DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
        }

        RectPx grp_mru{mx + 14, my + 180, mw - 28, 224};
        draw_cype_group_box(grp_mru, "2. Últimos Ficheros de Obra (.ed3) Abiertos o Guardados");
        const auto& recents = ctx->app->welcome_screen().ultimos_ficheros();
        int ry = grp_mru.y + 26;
        for (std::size_t i = 0; i < recents.size() && i < 5; ++i) {
            RectPx rrc{grp_mru.x + 12, ry, grp_mru.width - 24, 34};
            const bool sel = (i == dlg.selected_recent_index());
            FillRectColor(hdc, rrc, sel ? RgbColor{219, 234, 254} : RgbColor{255, 255, 255});
            DrawBorderRect(hdc, rrc, sel ? RgbColor{36, 114, 200} : RgbColor{195, 200, 208});
            DrawTextUtf8(hdc, {rrc.x + 10, rrc.y, rrc.width - 20, rrc.height},
                         recents[i].display_path + "  —  " + recents[i].description,
                         {20, 48, 92}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, sel ? ctx->font_bold : ctx->font_ui);
            ctx->hit_regions.push_back({rrc, "ED3_MRU_SELECT_" + std::to_string(i), recents[i].display_path});
            ry += 38;
        }

        draw_cype_button({mx + mw - 344, my + mh - 36, 116, 24}, "Abrir .ed3",   "ED3_CONFIRM_OPEN");
        draw_cype_button({mx + mw - 220, my + mh - 36, 112, 24}, "Guardar .ed3", "ED3_CONFIRM_SAVE", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88,  24}, "Cerrar",       "MODAL_CANCEL");
    } else if (ctx->app->active_modal_dialog() == ActiveModalDialog::RejillaTrabajo) {
        // ====================================================================
        // Fase 16 (A-043): Diálogo Modal de Rejilla 3D de Trabajo (`Planos_Rejilla`)
        // ====================================================================
        const auto& dlg = ctx->app->dlg_rejilla_trabajo();
        const int mw = DialogoRejillaTrabajo::kWidthPx;
        const int mh = DialogoRejillaTrabajo::kHeightPx;
        const int mx = std::max(40, (win_w - mw) / 2);
        const int my = std::max(40, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, "Configuración de Rejilla Espacial 3D (Planos_Rejilla)");
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        const RgbColor txt_dark{20, 22, 26};
        RectPx grp{mx + 14, my + 36, mw - 28, mh - 86};
        draw_cype_group_box(grp, "Parámetros de Ejes X e Y de la Rejilla de Trabajo");

        DrawTextUtf8(hdc, {grp.x + 14, grp.y + 28, 180, 22}, "Separación ejes ΔX (m):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp.x + 200, grp.y + 27, 90, 24}, GuiEditField::RejillaPasoXM,
                           FormatDoubleCompact(dlg.paso_x_m(), 2), "EDIT_REJ_PASO_X");

        DrawTextUtf8(hdc, {grp.x + 310, grp.y + 28, 160, 22}, "Número de líneas X:", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp.x + 475, grp.y + 27, 80, 24}, GuiEditField::RejillaNumLineasX,
                           std::to_string(dlg.num_lineas_x()), "EDIT_REJ_NUM_X");

        DrawTextUtf8(hdc, {grp.x + 14, grp.y + 64, 180, 22}, "Separación ejes ΔY (m):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp.x + 200, grp.y + 63, 90, 24}, GuiEditField::RejillaPasoYM,
                           FormatDoubleCompact(dlg.paso_y_m(), 2), "EDIT_REJ_PASO_Y");

        DrawTextUtf8(hdc, {grp.x + 310, grp.y + 64, 160, 22}, "Número de líneas Y:", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp.x + 475, grp.y + 63, 80, 24}, GuiEditField::RejillaNumLineasY,
                           std::to_string(dlg.num_lineas_y()), "EDIT_REJ_NUM_Y");

        draw_cype_checkbox({grp.x + 14, grp.y + 100, 340, 22}, dlg.visible(),
                           "Dibujar rejilla visible en el lienzo 3D", "CHK_REJ_VISIBLE");

        DrawTextUtf8(hdc, {grp.x + 14, grp.y + 132, grp.width - 28, 22},
                     dlg.resumen_lineas(), {20, 65, 130},
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);

        // Vista previa gráfica 2D de la rejilla X-Y
        RectPx prev_rc{grp.x + 14, grp.y + 162, grp.width - 28, grp.height - 174};
        FillRectColor(hdc, prev_rc, {15, 23, 42});
        DrawBorderRect(hdc, prev_rc, {71, 85, 105});
        const int nx = static_cast<int>(std::min<std::uint32_t>(dlg.num_lineas_x(), 12));
        const int ny = static_cast<int>(std::min<std::uint32_t>(dlg.num_lineas_y(), 12));
        HPEN gpen = CreatePen(PS_SOLID, 1, RGB(56, 189, 248));
        HGDIOBJ old_p = SelectObject(hdc, gpen);
        for (int i = 0; i < nx; ++i) {
            const int px = prev_rc.x + 24 + (nx > 1 ? i * (prev_rc.width - 48) / (nx - 1) : 0);
            MoveToEx(hdc, px, prev_rc.y + 14, nullptr);
            LineTo(hdc, px, prev_rc.bottom() - 14);
        }
        for (int j = 0; j < ny; ++j) {
            const int py = prev_rc.y + 14 + (ny > 1 ? j * (prev_rc.height - 28) / (ny - 1) : 0);
            MoveToEx(hdc, prev_rc.x + 24, py, nullptr);
            LineTo(hdc, prev_rc.right() - 24, py);
        }
        SelectObject(hdc, old_p);
        DeleteObject(gpen);

        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar",  "REJ_CONFIRM_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    } else if (ctx->app->active_modal_dialog() == ActiveModalDialog::PushoverCapacidad) {
        // ====================================================================
        // Fase 16 (A-044): Diálogo Modal de Curva de Capacidad Pushover N2,
        // Espectro ADRS y Estado de Rótulas Plásticas (`PO_curva_capacidad`)
        // ====================================================================
        const auto& dlg = ctx->app->dlg_pushover_capacidad();
        const auto& res = dlg.resultado();
        const int mw = DialogoPushoverCapacidad::kWidthPx;
        const int mh = DialogoPushoverCapacidad::kHeightPx;
        const int mx = std::max(30, (win_w - mw) / 2);
        const int my = std::max(30, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, "Análisis Sísmico No Lineal Pushover N2 — Curva de Capacidad y Rótulas Plásticas (pushover.dll)");
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        const RgbColor txt_dark{20, 22, 26};
        RectPx grp_cfg{mx + 12, my + 34, 340, mh - 82};
        draw_cype_group_box(grp_cfg, "1. Parámetros y Punto de Desempeño N2");

        DrawTextUtf8(hdc, {grp_cfg.x + 12, grp_cfg.y + 26, 170, 22}, "Nudo de control ID:", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_cfg.x + 190, grp_cfg.y + 25, 130, 22}, GuiEditField::PushoverNudoCtrlId,
                           std::to_string(dlg.nudo_control_id()), "EDIT_PO_NUDO_CTRL");

        DrawTextUtf8(hdc, {grp_cfg.x + 12, grp_cfg.y + 56, 170, 22}, "Número de escalones:", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_cfg.x + 190, grp_cfg.y + 55, 130, 22}, GuiEditField::PushoverNumPasos,
                           std::to_string(dlg.num_pasos()), "EDIT_PO_PASOS");

        DrawTextUtf8(hdc, {grp_cfg.x + 12, grp_cfg.y + 86, 170, 22}, "Despl. objetivo máx (m):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp_cfg.x + 190, grp_cfg.y + 85, 130, 22}, GuiEditField::PushoverDespMaxM,
                           FormatDoubleCompact(dlg.desplazamiento_objetivo_max_m(), 3), "EDIT_PO_DESP_MAX");

        draw_cype_button({grp_cfg.x + 12, grp_cfg.y + 118, 150, 24}, "Empuje +X (1,0,0)", "BTN_PO_DIR_X", dlg.direccion_empuje().x >= 0.5);
        draw_cype_button({grp_cfg.x + 170, grp_cfg.y + 118, 150, 24}, "Empuje +Y (0,1,0)", "BTN_PO_DIR_Y", dlg.direccion_empuje().y >= 0.5);
        draw_cype_button({grp_cfg.x + 12, grp_cfg.y + 150, 308, 26}, "Recalcular Curva Pushover N2", "BTN_PO_RECALC", true);

        int py_res = grp_cfg.y + 188;
        auto draw_po_kv = [&](std::string_view k, std::string_view v) {
            DrawTextUtf8(hdc, {grp_cfg.x + 12, py_res, 185, 20}, k, {55, 65, 81}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
            DrawTextUtf8(hdc, {grp_cfg.x + 198, py_res, 126, 20}, v, {15, 23, 42}, DT_RIGHT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
            py_res += 22;
        };
        draw_po_kv("Cortante fluencia Vy:", FormatDoubleCompact(res.cortante_fluencia_vy_kn, 1) + " kN");
        draw_po_kv("Despl. fluencia dy:", FormatDoubleCompact(res.desplazamiento_fluencia_dy_m * 1000.0, 2) + " mm");
        draw_po_kv("Cortante máximo Vmax:", FormatDoubleCompact(res.cortante_maximo_vmax_kn, 1) + " kN");
        draw_po_kv("Despl. último du:", FormatDoubleCompact(res.desplazamiento_ultimo_du_m * 1000.0, 2) + " mm");
        draw_po_kv("Ductilidad disp. μ:", FormatDoubleCompact(res.ductilidad_disponible_mu, 2));
        draw_po_kv("Periodo efectivo T_eff:", FormatDoubleCompact(res.periodo_efectivo_teff_s, 3) + " s");
        draw_po_kv("Pto. Desempeño V_p:", FormatDoubleCompact(res.cortante_basal_desempeno_kn, 1) + " kN");
        draw_po_kv("Pto. Desempeño d_p:", FormatDoubleCompact(res.desplazamiento_desempeno_m * 1000.0, 2) + " mm");
        if (!res.curva_capacidad.empty()) {
            const auto& last_st = res.curva_capacidad.back();
            draw_po_kv("Rótulas (IO / LS / CP):",
                       std::to_string(last_st.num_rotulas_io) + " / " +
                       std::to_string(last_st.num_rotulas_ls) + " / " +
                       std::to_string(last_st.num_rotulas_cp));
        }

        // Gráfica 2D de la Curva de Capacidad V_base (kN) vs Desplazamiento de Techo (mm) + Bilinealización + Punto de Desempeño
        RectPx grp_plot{mx + 362, my + 34, mw - 374, mh - 82};
        draw_cype_group_box(grp_plot, "2. Gráfica Curva de Capacidad V_base (kN) - δ_control (mm), Bilineal N2 y Rótulas (IO/LS/CP)");
        RectPx canvas{grp_plot.x + 14, grp_plot.y + 26, grp_plot.width - 28, grp_plot.height - 76};
        FillRectColor(hdc, canvas, {15, 23, 42});
        DrawBorderRect(hdc, canvas, {71, 85, 105});

        const double max_d_m = std::max(0.01, res.desplazamiento_ultimo_du_m * 1.12);
        const double max_v_kn = std::max(10.0, res.cortante_maximo_vmax_kn * 1.15);
        auto map_po_pt = [&](double d_m, double v_kn) -> POINT {
            const double fx = std::clamp(d_m / max_d_m, 0.0, 1.0);
            const double fy = std::clamp(v_kn / max_v_kn, 0.0, 1.0);
            return POINT{
                canvas.x + 36 + static_cast<int>(fx * (canvas.width - 54)),
                canvas.bottom() - 28 - static_cast<int>(fy * (canvas.height - 46))
            };
        };

        // Ejes del gráfico
        HPEN ax_pen = CreatePen(PS_SOLID, 1, RGB(100, 116, 139));
        HGDIOBJ old_po_pen = SelectObject(hdc, ax_pen);
        MoveToEx(hdc, canvas.x + 36, canvas.y + 14, nullptr);
        LineTo(hdc, canvas.x + 36, canvas.bottom() - 28);
        LineTo(hdc, canvas.right() - 14, canvas.bottom() - 28);

        // Bilinealización FEMA 356 / EC8 Anexo B (línea discontinua ámbar)
        HPEN bilin_pen = CreatePen(PS_DASH, 1, RGB(250, 204, 21));
        SelectObject(hdc, bilin_pen);
        const POINT p0 = map_po_pt(0.0, 0.0);
        const POINT py = map_po_pt(res.desplazamiento_fluencia_dy_m, res.cortante_fluencia_vy_kn);
        const POINT pu = map_po_pt(res.desplazamiento_ultimo_du_m, res.cortante_maximo_vmax_kn);
        MoveToEx(hdc, p0.x, p0.y, nullptr);
        LineTo(hdc, py.x, py.y);
        LineTo(hdc, pu.x, pu.y);

        // Curva de capacidad Pushover (verde cian continuo)
        HPEN cap_pen = CreatePen(PS_SOLID, 2, RGB(34, 197, 94));
        SelectObject(hdc, cap_pen);
        if (!res.curva_capacidad.empty()) {
            const POINT s0 = map_po_pt(res.curva_capacidad.front().desplazamiento_control_m,
                                       res.curva_capacidad.front().cortante_basal_kn);
            MoveToEx(hdc, s0.x, s0.y, nullptr);
            for (const auto& st : res.curva_capacidad) {
                const POINT sp = map_po_pt(st.desplazamiento_control_m, st.cortante_basal_kn);
                LineTo(hdc, sp.x, sp.y);
            }
        }

        // Punto de desempeño (Performance Point) en rojo/magenta brillante
        if (res.tiene_punto_desempeno) {
            const POINT pp = map_po_pt(res.desplazamiento_desempeno_m, res.cortante_basal_desempeno_kn);
            FillRectColor(hdc, {pp.x - 5, pp.y - 5, 10, 10}, {244, 63, 94});
            DrawBorderRect(hdc, {pp.x - 5, pp.y - 5, 10, 10}, {255, 255, 255});
        }

        SelectObject(hdc, old_po_pen);
        DeleteObject(cap_pen);
        DeleteObject(bilin_pen);
        DeleteObject(ax_pen);

        DrawTextUtf8(hdc, {grp_plot.x + 14, canvas.bottom() + 6, grp_plot.width - 28, 36},
                     dlg.diagnostico_en_vivo(), {20, 65, 130},
                     DT_LEFT | DT_TOP | DT_WORDBREAK, ctx->font_small);

        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar", "PO_CONFIRM_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cerrar",  "MODAL_CANCEL");
    } else if (ctx->app->active_modal_dialog() == ActiveModalDialog::ResistenciaFuego) {
        // ====================================================================
        // Fase 16 (A-044): Diálogo Modal de Resistencia al Fuego (`rstfuego.dll`)
        // ====================================================================
        const auto& dlg = ctx->app->dlg_resistencia_fuego();
        const int mw = DialogoResistenciaFuego::kWidthPx;
        const int mh = DialogoResistenciaFuego::kHeightPx;
        const int mx = std::max(40, (win_w - mw) / 2);
        const int my = std::max(40, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, "Comprobación de Resistencia al Fuego y Revestimiento Ignífugo (rstfuego.dll)");
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        const RgbColor txt_dark{20, 22, 26};
        RectPx grp{mx + 14, my + 36, mw - 28, mh - 86};
        draw_cype_group_box(grp, "Datos de Comprobación, Exposición de Caras y Protección");

        draw_cype_checkbox({grp.x + 14, grp.y + 26, 420, 22}, dlg.comprobar_fuego_activo(),
                           "Comprobar resistencia al fuego (curva normalizada ISO 834)", "CHK_FUEGO_ACTIVO");

        DrawTextUtf8(hdc, {grp.x + 14, grp.y + 60, 210, 22}, "Resistencia requerida (R):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_combo({grp.x + 230, grp.y + 59, 180, 24}, GuiDropdownId::FuegoClaseResistencia,
                        dlg.clase_resistencia(), "DD_OPEN_FUEGO_CLASE");

        DrawTextUtf8(hdc, {grp.x + 14, grp.y + 96, 210, 22}, "Tipo de revestimiento:", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_combo({grp.x + 230, grp.y + 95, 340, 24}, GuiDropdownId::FuegoTipoRevestimiento,
                        dlg.tipo_revestimiento(), "DD_OPEN_FUEGO_REV");

        DrawTextUtf8(hdc, {grp.x + 14, grp.y + 132, 210, 22}, "Exposición al fuego:", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_radio({grp.x + 230, grp.y + 132, 160, 22}, dlg.caras_expuestas() == 4,
                        "4 caras expuestas", "RAD_FUEGO_4CARAS");
        draw_cype_radio({grp.x + 400, grp.y + 132, 185, 22}, dlg.caras_expuestas() == 3,
                        "3 caras (bajo forjado)", "RAD_FUEGO_3CARAS");

        DrawTextUtf8(hdc, {grp.x + 14, grp.y + 168, 210, 22}, "Espesor revestimiento (mm):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp.x + 230, grp.y + 167, 110, 24}, GuiEditField::FuegoEspesorRevMm,
                           FormatDoubleCompact(dlg.espesor_revestimiento_mm(), 2), "EDIT_FUEGO_ESP_MM");

        DrawTextUtf8(hdc, {grp.x + 14, grp.y + 204, 210, 22}, "Temperatura crítica (°C):", txt_dark,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_edit_box({grp.x + 230, grp.y + 203, 110, 24}, GuiEditField::FuegoTempCriticaBarraC,
                           FormatDoubleCompact(dlg.temperatura_critica_c(), 1), "EDIT_FUEGO_TEMP_C");

        draw_cype_checkbox({grp.x + 14, grp.y + 244, 460, 22}, dlg.aplicar_a_toda_la_obra(),
                           "Aplicar configuración a todas las barras de la estructura", "CHK_FUEGO_ALL_BARS");

        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar",  "FUEGO_CONFIRM_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    } else if (ctx->app->active_modal_dialog() == ActiveModalDialog::OpcionesCimentacion) {
        // ====================================================================
        // Fase 16 (A-045): Diálogo Modal de Opciones y Tablas de Armado de Cimentación
        // ====================================================================
        const auto& dlg = ctx->app->dlg_opciones_cimentacion();
        const auto& opc = dlg.opciones();
        const int mw = DialogoOpcionesCimentacion::kWidthPx;
        const int mh = DialogoOpcionesCimentacion::kHeightPx;
        const int mx = std::max(40, (win_w - mw) / 2);
        const int my = std::max(40, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, "Opciones Generales y Tablas de Armado de Cimentación (planocim.dll / zptipos.dll / vigacim.dll)");
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        // Pestañas superiores del diálogo
        draw_cype_button({mx + 14,  my + 34, 240, 26}, "1. Opciones de Cálculo",     "OPCCIM_TAB_0", dlg.active_tab_index() == 0);
        draw_cype_button({mx + 258, my + 34, 240, 26}, "2. Tabla Armado Zapatas",    "OPCCIM_TAB_1", dlg.active_tab_index() == 1);
        draw_cype_button({mx + 502, my + 34, 260, 26}, "3. Tabla Vigas y Pilotes",   "OPCCIM_TAB_2", dlg.active_tab_index() == 2);

        const RgbColor txt_dark{20, 22, 26};
        RectPx grp{mx + 14, my + 66, mw - 28, mh - 114};
        if (dlg.active_tab_index() == 0) {
            draw_cype_group_box(grp, "Recubrimientos, Hormigón de Limpieza, Mermas de Acero y Fisuración");
            DrawTextUtf8(hdc, {grp.x + 14, grp.y + 30, 250, 22}, "Recubrimiento inferior (mm):", txt_dark,
                         DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
            draw_cype_edit_box({grp.x + 275, grp.y + 29, 110, 24}, GuiEditField::OpcCimRecInfMm,
                               FormatDoubleCompact(opc.recubrimiento_inferior_mm, 1), "EDIT_OPCCIM_REC_INF");

            DrawTextUtf8(hdc, {grp.x + 14, grp.y + 66, 250, 22}, "Recubrimiento lateral / superior (mm):", txt_dark,
                         DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
            draw_cype_edit_box({grp.x + 275, grp.y + 65, 110, 24}, GuiEditField::OpcCimRecLatMm,
                               FormatDoubleCompact(opc.recubrimiento_lateral_mm, 1), "EDIT_OPCCIM_REC_LAT");

            DrawTextUtf8(hdc, {grp.x + 14, grp.y + 102, 250, 22}, "Espesor hormigón de limpieza (m):", txt_dark,
                         DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
            draw_cype_edit_box({grp.x + 275, grp.y + 101, 110, 24}, GuiEditField::OpcCimLimpiezaM,
                               FormatDoubleCompact(opc.espesor_hormigon_limpieza_m, 2), "EDIT_OPCCIM_LIMP");

            DrawTextUtf8(hdc, {grp.x + 14, grp.y + 138, 250, 22}, "Porcentaje de mermas de acero (%):", txt_dark,
                         DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
            draw_cype_edit_box({grp.x + 275, grp.y + 137, 110, 24}, GuiEditField::OpcCimMermaPct,
                               FormatDoubleCompact(opc.porcentaje_mermas_acero, 1), "EDIT_OPCCIM_MERMA");

            draw_cype_checkbox({grp.x + 14, grp.y + 178, 480, 22}, opc.comprobar_fisuracion,
                               "Comprobar estado límite de fisuración en zapatas y encepados (w_max = 0.30 mm)",
                               "CHK_OPCCIM_FISURACION");
        } else if (dlg.active_tab_index() == 1) {
            draw_cype_group_box(grp, "Tabla Normalizada de Parrillas de Armado de Zapatas (tbzapata_aislada)");
            int ty = grp.y + 28;
            for (std::size_t i = 0; i < dlg.tabla_zapatas().size() && i < 11; ++i) {
                const auto& e = dlg.tabla_zapatas()[i];
                RectPx row{grp.x + 14, ty, grp.width - 28, 26};
                FillRectColor(hdc, row, (i % 2 == 0) ? RgbColor{255, 255, 255} : RgbColor{245, 247, 250});
                DrawBorderRect(hdc, row, {205, 210, 218});
                DrawTextUtf8(hdc, {row.x + 10, row.y, row.width - 20, row.height},
                             "Entrada #" + std::to_string(i + 1) + ":  " + e.etiqueta +
                             "   |   Diámetro = Ø" + FormatDoubleCompact(e.diametro_mm, 0) +
                             " mm   |   Separación = " + FormatDoubleCompact(e.separacion_m * 100.0, 0) +
                             " cm   |   Cuantía = " + FormatDoubleCompact(e.cuantia_cm2_m, 2) + " cm²/m",
                             {20, 48, 92}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                ty += 30;
            }
        } else {
            draw_cype_group_box(grp, "Catálogo de Secciones de Vigas de Atado, Centradoras y Pilotes (tbvigcim / ezbibplt)");
            int ty = grp.y + 28;
            for (std::size_t i = 0; i < dlg.tabla_vigas().size() && i < 8; ++i) {
                const auto& v = dlg.tabla_vigas()[i];
                RectPx row{grp.x + 14, ty, grp.width - 28, 26};
                FillRectColor(hdc, row, (i % 2 == 0) ? RgbColor{255, 255, 255} : RgbColor{245, 247, 250});
                DrawBorderRect(hdc, row, {205, 210, 218});
                DrawTextUtf8(hdc, {row.x + 10, row.y, row.width - 20, row.height},
                             v.codigo + " (" + (v.es_centradora ? "Viga Centradora" : "Viga de Atado") + "): " +
                             FormatDoubleCompact(v.ancho_b_m * 100.0, 0) + "x" + FormatDoubleCompact(v.canto_h_m * 100.0, 0) +
                             " cm | Sup: " + std::to_string(v.num_barras_sup) + "Ø" + FormatDoubleCompact(v.diametro_sup_mm, 0) +
                             " | Inf: " + std::to_string(v.num_barras_inf) + "Ø" + FormatDoubleCompact(v.diametro_inf_mm, 0) +
                             " | Estr: Ø" + FormatDoubleCompact(v.diametro_estribos_mm, 0) + "c/" + FormatDoubleCompact(v.separacion_estribos_m * 100.0, 0),
                             {20, 48, 92}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                ty += 30;
            }
        }

        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar",  "OPCCIM_CONFIRM_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    }

    // 8.70 Fase 17 (A-046..A-047) y Fase 18 (A-050..A-051): Diálogos Modales de Láminas MEF, Biblioteca de Perfiles, Capas/Referencias, Niveles/Plantas, Tirantes/Rótulas y Compositor de Planos
    else if (ctx->app->active_modal_dialog() == ActiveModalDialog::PropiedadesLaminaMef) {
        const auto& dlg = ctx->app->dlg_propiedades_lamina_mef();
        const int mw = 700;
        const int mh = 430;
        const int mx = (win_w - mw) / 2;
        const int my = std::max(36, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, "Propiedades de Láminas MEF y Mallado (Laminas_editar_discretizacion / matlam.dll)");
        DrawBorderRect(hdc, mrc, {110, 20, 20});
        RectPx grp{mx + 14, my + 38, mw - 28, mh - 86};
        draw_cype_group_box(grp, "Espesor, Material, Vinculación Perimetral y Discretización MEF");
        DrawTextUtf8(hdc, {grp.x + 14, grp.y + 26, grp.width - 28, 22},
                     "Espesor h = " + FormatDoubleCompact(dlg.espesor_m() * 1000.0, 1) + " mm   |   Paso de malla máx. = " +
                     FormatDoubleCompact(dlg.tamano_discretizacion_m(), 2) + " m   |   Material = " + dlg.material(),
                     {20, 48, 92}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
        draw_cype_checkbox({grp.x + 14, grp.y + 58, 300, 22}, dlg.invertir_eje_z(), "Invertir sentido del eje local Z", "LAMMEF_TOGGLE_INT");
        draw_cype_checkbox({grp.x + 330, grp.y + 58, 320, 22}, dlg.aplicar_vinc_a_todas_las_aristas(), "Aplicar vinculación a todas las aristas", "LAMMEF_TOGGLE_ALL");
        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar", "MODAL_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    }
    else if (ctx->app->active_modal_dialog() == ActiveModalDialog::BibliotecaPerfiles) {
        const auto& dlg = ctx->app->dlg_biblioteca_perfiles();
        const int mw = 740;
        const int mh = 460;
        const int mx = (win_w - mw) / 2;
        const int my = std::max(36, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, "Gestión y Biblioteca de Series de Perfiles (Barra_GestionPerfiles / gesperf.dll)");
        DrawBorderRect(hdc, mrc, {110, 20, 20});
        RectPx grp{mx + 14, my + 38, mw - 28, mh - 86};
        draw_cype_group_box(grp, "Serie activa: " + dlg.serie_activa() + "   |   Perfil seleccionado: " + dlg.perfil_seleccionado());
        const auto& p = dlg.borrador_perfil();
        DrawTextUtf8(hdc, {grp.x + 14, grp.y + 28, grp.width - 28, 22},
                     "h = " + FormatDoubleCompact(p.h_mm, 1) + " mm  |  b = " + FormatDoubleCompact(p.b_mm, 1) +
                     " mm  |  tw = " + FormatDoubleCompact(p.tw_mm, 1) + " mm  |  tf = " + FormatDoubleCompact(p.tf_mm, 1) +
                     " mm  |  A = " + FormatDoubleCompact(p.area_cm2, 2) + " cm²  |  Iy = " + FormatDoubleCompact(p.iy_cm4, 1) + " cm⁴",
                     {20, 48, 92}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar", "MODAL_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    }
    else if (ctx->app->active_modal_dialog() == ActiveModalDialog::GestionCapasReferencias) {
        const auto& dlg = ctx->app->dlg_gestion_capas_referencias();
        const int mw = 760;
        const int mh = 480;
        const int mx = (win_w - mw) / 2;
        const int my = std::max(36, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, "Gestión de Capas, Numeración y Referencias 3D (Planos_Capas / Planos_Referencias)");
        DrawBorderRect(hdc, mrc, {110, 20, 20});
        RectPx grp{mx + 14, my + 38, mw - 28, mh - 86};
        draw_cype_group_box(grp, "Capas de Obra (" + std::to_string(dlg.capas().size()) + ") y Referencias Visibles en Lienzo 3D");
        const auto& ref = dlg.referencias();
        draw_cype_checkbox({grp.x + 14, grp.y + 26, 220, 20}, ref.mostrar_numeracion_nudos, "Numeración de nudos (N1...)", "REF_TOGGLE_NUDOS");
        draw_cype_checkbox({grp.x + 250, grp.y + 26, 220, 20}, ref.mostrar_numeracion_barras, "Numeración de barras (B1...)", "REF_TOGGLE_BARRAS");
        draw_cype_checkbox({grp.x + 486, grp.y + 26, 220, 20}, ref.mostrar_perfil_barras, "Perfil descrito (IPE...)", "REF_TOGGLE_PERFIL");
        draw_cype_checkbox({grp.x + 14, grp.y + 50, 220, 20}, ref.mostrar_longitud_barras, "Longitud de barras (L = m)", "REF_TOGGLE_LONG");
        draw_cype_checkbox({grp.x + 250, grp.y + 50, 220, 20}, ref.mostrar_etiquetas_pilares_vigas, "Etiquetas pilares/vigas (P/V-)", "REF_TOGGLE_ETIQ");
        draw_cype_checkbox({grp.x + 486, grp.y + 50, 230, 20}, dlg.representar_usando_colores_capas(), "Colorear por capas (RGB)", "REF_TOGGLE_COLOR_CAPAS");
        int ry = grp.y + 82;
        for (std::size_t i = 0; i < dlg.capas().size() && i < 8; ++i) {
            const auto& c = dlg.capas()[i];
            RectPx row{grp.x + 14, ry, grp.width - 28, 24};
            FillRectColor(hdc, row, (i % 2 == 0) ? RgbColor{255, 255, 255} : RgbColor{245, 247, 250});
            DrawBorderRect(hdc, row, {205, 210, 218});
            const std::uint8_t cr = static_cast<std::uint8_t>((c.color_rgb >> 16) & 0xFF);
            const std::uint8_t cg = static_cast<std::uint8_t>((c.color_rgb >> 8) & 0xFF);
            const std::uint8_t cb = static_cast<std::uint8_t>(c.color_rgb & 0xFF);
            FillRectColor(hdc, {row.x + 6, row.y + 4, 16, 16}, {cr, cg, cb});
            DrawTextUtf8(hdc, {row.x + 30, row.y, row.width - 40, row.height},
                         "[" + std::to_string(c.id) + "] " + c.nombre + "   |   " +
                         (c.visible ? "VISIBLE" : "OCULTA") + "   |   " + (c.bloqueada ? "BLOQUEADA" : "EDITABLE"),
                         {20, 48, 92}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
            ry += 27;
        }
        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar", "MODAL_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    }
    else if (ctx->app->active_modal_dialog() == ActiveModalDialog::NivelesPlantas) {
        const auto& dlg = ctx->app->dlg_niveles_plantas();
        const int mw = 740;
        const int mh = 450;
        const int mx = (win_w - mw) / 2;
        const int my = std::max(36, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, "Gestión de Niveles y Plantas (Planos_Niveles / Obra_Plantas — pngrupla.dll)");
        DrawBorderRect(hdc, mrc, {110, 20, 20});
        RectPx grp{mx + 14, my + 38, mw - 28, mh - 86};
        draw_cype_group_box(grp, "Niveles Horizontales Definidos (" + std::to_string(dlg.niveles().size()) + ")");
        int ry = grp.y + 28;
        for (std::size_t i = 0; i < dlg.niveles().size() && i < 8; ++i) {
            const auto& n = dlg.niveles()[i];
            RectPx row{grp.x + 14, ry, grp.width - 28, 26};
            FillRectColor(hdc, row, (i == dlg.selected_index()) ? RgbColor{225, 238, 255} : RgbColor{255, 255, 255});
            DrawBorderRect(hdc, row, {205, 210, 218});
            DrawTextUtf8(hdc, {row.x + 10, row.y, row.width - 20, row.height},
                         "Nivel " + std::to_string(n.id) + ": " + n.nombre + "   |   Cota Z = " +
                         FormatDoubleCompact(n.cota_z_m, 2) + " m   |   Altura H = " +
                         FormatDoubleCompact(n.altura_m, 2) + " m   |   Grupo " + std::to_string(n.grupo_id),
                         {20, 48, 92}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
            ry += 30;
        }
        draw_cype_checkbox({grp.x + 14, grp.y + grp.height - 34, 380, 22},
                           dlg.generar_vistas_2d_al_aplicar(),
                           "Generar vistas 2D de planta en el gestor de vistas MDI", "NIV_TOGGLE_VISTAS2D");
        draw_cype_button({grp.x + 410, grp.y + grp.height - 34, 140, 24}, "+ Añadir Nivel", "NIV_ADD_LEVEL");
        draw_cype_button({grp.x + 560, grp.y + grp.height - 34, 130, 24}, "Borrar Nivel", "NIV_DEL_LEVEL");
        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar", "MODAL_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    }
    else if (ctx->app->active_modal_dialog() == ActiveModalDialog::CuadrosTirantesRotulas) {
        const auto& dlg = ctx->app->dlg_cuadros_tirantes_rotulas();
        const int mw = 780;
        const int mh = 480;
        const int mx = (win_w - mw) / 2;
        const int my = std::max(36, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, "Cuadros de Tirantes y Rótulas Plásticas FEMA 356 (Barra_Tirantes / PO_rotulas)");
        DrawBorderRect(hdc, mrc, {110, 20, 20});
        draw_cype_button({mx + 14, my + 34, 240, 24}, "1. Cuadros de Tirantes (San Andrés)", "TIRROT_TAB_0", dlg.active_tab_index() == 0);
        draw_cype_button({mx + 260, my + 34, 260, 24}, "2. Rótulas Plásticas No Lineales", "TIRROT_TAB_1", dlg.active_tab_index() == 1);
        RectPx grp{mx + 14, my + 64, mw - 28, mh - 112};
        if (dlg.active_tab_index() == 0) {
            const auto& cuadros = ctx->app->obra().estructura().cuadros_tirantes;
            draw_cype_group_box(grp, "Cuadros de Arriostramiento de Tirantes (" + std::to_string(cuadros.size()) + ")");
            DrawTextUtf8(hdc, {grp.x + 14, grp.y + 26, grp.width - 28, 22},
                         dlg.ultimo_mensaje().empty() ? "Verificación geométrica de coplanaridad, rigidez y recuadro perimetral." : dlg.ultimo_mensaje(),
                         {20, 48, 92}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
            int ry = grp.y + 56;
            for (std::size_t i = 0; i < cuadros.size() && i < 6; ++i) {
                const auto& ct = cuadros[i];
                RectPx row{grp.x + 14, ry, grp.width - 28, 24};
                FillRectColor(hdc, row, (i % 2 == 0) ? RgbColor{255, 255, 255} : RgbColor{245, 247, 250});
                DrawBorderRect(hdc, row, {205, 210, 218});
                DrawTextUtf8(hdc, {row.x + 10, row.y, row.width - 20, row.height},
                             "Cuadro #" + std::to_string(ct.id) + ": Diagonal 1 = B" + std::to_string(ct.barra_diagonal_1_id) +
                             "  |  Diagonal 2 = B" + std::to_string(ct.barra_diagonal_2_id) + "  |  " +
                             (ct.geometricamente_valido ? "VÁLIDO" : "INVÁLIDO"),
                             ct.geometricamente_valido ? RgbColor{18, 108, 46} : RgbColor{180, 28, 28},
                             DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                ry += 28;
            }
            draw_cype_button({grp.x + 14, grp.y + grp.height - 34, 240, 24}, "Detectar todos los cuadros", "TIRROT_DETECT_ALL");
        } else {
            draw_cype_group_box(grp, "Catálogo de Rótulas Plásticas FEMA 356 (" + std::to_string(dlg.catalogo_rotulas().size()) + ")");
            int ry = grp.y + 28;
            for (std::size_t i = 0; i < dlg.catalogo_rotulas().size() && i < 6; ++i) {
                const auto& r = dlg.catalogo_rotulas()[i];
                RectPx row{grp.x + 14, ry, grp.width - 28, 26};
                FillRectColor(hdc, row, (i % 2 == 0) ? RgbColor{255, 255, 255} : RgbColor{245, 247, 250});
                DrawBorderRect(hdc, row, {205, 210, 218});
                DrawTextUtf8(hdc, {row.x + 10, row.y, row.width - 20, row.height},
                             r.nombre + "  |  IO = " + FormatDoubleCompact(r.rotacion_plastica_io_rad, 4) +
                             " rad  |  LS = " + FormatDoubleCompact(r.rotacion_plastica_ls_rad, 4) +
                             " rad  |  CP = " + FormatDoubleCompact(r.rotacion_plastica_cp_rad, 4) + " rad",
                             {20, 48, 92}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                ry += 30;
            }
            draw_cype_button({grp.x + 14, grp.y + grp.height - 34, 260, 24}, "Asignar rótula a barras activas", "TIRROT_ASSIGN_HINGE");
        }
        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar", "MODAL_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    }
    else if (ctx->app->active_modal_dialog() == ActiveModalDialog::CompositorPlanosObra) {
        const auto& dlg = ctx->app->dlg_compositor_planos_obra();
        const int mw = 900;
        const int mh = 560;
        const int mx = (win_w - mw) / 2;
        const int my = std::max(36, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, "Composición de Planos de Obra y Mediciones (Archivo_Planos — enplanos.dll / cypeplan.dll)");
        DrawBorderRect(hdc, mrc, {110, 20, 20});
        RectPx grp_cfg{mx + 14, my + 36, 360, mh - 84};
        draw_cype_group_box(grp_cfg, "Formato, Escala, Planos y Mediciones");
        DrawTextUtf8(hdc, {grp_cfg.x + 12, grp_cfg.y + 24, grp_cfg.width - 24, 20},
                     "Formato: " + std::string(DialogoCompositorPlanosObra::nombre_formato_hoja(dlg.formato_hoja())) +
                     "   |   Escala: " + dlg.hoja_compuesta().cajetin.escala,
                     {20, 48, 92}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
        draw_cype_checkbox({grp_cfg.x + 12, grp_cfg.y + 52, 330, 20}, dlg.incluir_estructura_3d(), "Plano de Estructura 3D y Alzados", "PLAN_CHK_3D");
        draw_cype_checkbox({grp_cfg.x + 12, grp_cfg.y + 76, 330, 20}, dlg.incluir_porticos_vigas(), "Plano de Pórticos y Vigas", "PLAN_CHK_PORT");
        draw_cype_checkbox({grp_cfg.x + 12, grp_cfg.y + 100, 330, 20}, dlg.incluir_cuadro_pilares(), "Cuadro de Pilares", "PLAN_CHK_PIL");
        draw_cype_checkbox({grp_cfg.x + 12, grp_cfg.y + 124, 330, 20}, dlg.incluir_uniones_metalicas(), "Detalles de Uniones Soldadas/Atornilladas", "PLAN_CHK_UNI");
        draw_cype_checkbox({grp_cfg.x + 12, grp_cfg.y + 148, 330, 20}, dlg.incluir_placas_anclaje(), "Detalles de Placas de Anclaje", "PLAN_CHK_PLAC");
        draw_cype_checkbox({grp_cfg.x + 12, grp_cfg.y + 172, 330, 20}, dlg.incluir_planta_cimentacion(), "Planta de Cimentación y Zapatas", "PLAN_CHK_CIM");
        draw_cype_checkbox({grp_cfg.x + 12, grp_cfg.y + 196, 330, 20}, dlg.tiene_detalle_constructivo("EAC001"), "Detalles Constructivos (EAC001 / CSZ002)", "PLAN_CHK_DET");
        draw_cype_checkbox({grp_cfg.x + 12, grp_cfg.y + 220, 330, 20}, dlg.incluir_cuadro_mediciones(), "Cuadro de Mediciones de Obra", "PLAN_CHK_MED");

        const auto& med = dlg.medicion_estructura();
        const double peso_acero_total = med.peso_total_acero_laminado_kg + med.peso_total_acero_conformado_kg + med.peso_total_placas_y_pernos_kg;
        DrawTextUtf8(hdc, {grp_cfg.x + 12, grp_cfg.y + 254, grp_cfg.width - 24, 20},
                     "Acero Total: " + FormatDoubleCompact(peso_acero_total, 1) + " kg  |  Hormigón: " +
                     FormatDoubleCompact(med.volumen_total_hormigon_m3, 2) + " m³",
                     {18, 108, 46}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
        draw_cype_button({grp_cfg.x + 12, grp_cfg.y + 286, 104, 24}, "Exportar DXF", "PLAN_EXP_DXF");
        draw_cype_button({grp_cfg.x + 124, grp_cfg.y + 286, 104, 24}, "Exportar SVG", "PLAN_EXP_SVG");
        draw_cype_button({grp_cfg.x + 236, grp_cfg.y + 286, 104, 24}, "Exportar PDF", "PLAN_EXP_PDF");

        // Lienzo GDI de previsualización vectorial de la hoja con cajetín
        RectPx canvas{mx + 386, my + 44, mw - 402, mh - 94};
        FillRectColor(hdc, canvas, {255, 255, 255});
        DrawBorderRect(hdc, canvas, {40, 48, 64});
        const double sc_x = static_cast<double>(canvas.width - 20) / std::max(1.0, dlg.hoja_compuesta().ancho_hoja_mm);
        const double sc_y = static_cast<double>(canvas.height - 20) / std::max(1.0, dlg.hoja_compuesta().alto_hoja_mm);
        const double sc = std::min(sc_x, sc_y);
        HPEN pen_plan = CreatePen(PS_SOLID, 1, RGB(30, 58, 138));
        HGDIOBJ old_pen_plan = SelectObject(hdc, pen_plan);
        for (const auto& ln : dlg.hoja_compuesta().lineas) {
            const int x1 = canvas.x + 10 + static_cast<int>(ln.p1_mm.x * sc);
            const int y1 = canvas.y + canvas.height - 10 - static_cast<int>(ln.p1_mm.y * sc);
            const int x2 = canvas.x + 10 + static_cast<int>(ln.p2_mm.x * sc);
            const int y2 = canvas.y + canvas.height - 10 - static_cast<int>(ln.p2_mm.y * sc);
            MoveToEx(hdc, x1, y1, nullptr);
            LineTo(hdc, x2, y2);
        }
        SelectObject(hdc, old_pen_plan);
        DeleteObject(pen_plan);
        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar", "MODAL_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    }
    else if (ctx->app->active_modal_dialog() == ActiveModalDialog::GestionVistasMdi) {
        const auto& dlg = ctx->app->dlg_gestion_vistas_mdi();
        const auto& views = ctx->app->mdi_manager().views();
        const int mw = DialogoGestionVistasMdi::kWidthPx;
        const int mh = DialogoGestionVistasMdi::kHeightPx;
        const int mx = (win_w - mw) / 2;
        const int my = std::max(36, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, "Creación y Gestión de Vistas 2D/3D MDI (Ventana_AbrirNueva / dispoMDI.dll)");
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        // Columna izquierda: Crear nueva vista de trabajo (3D general/parcial, 2D XY/XZ/YZ, 3 puntos, pórtico 2 nudos)
        RectPx grp_new{mx + 14, my + 38, 380, mh - 86};
        draw_cype_group_box(grp_new, "1. Crear Nueva Vista 2D / 3D de Trabajo");
        draw_cype_radio({grp_new.x + 12, grp_new.y + 24, 340, 20}, dlg.modo_creacion() == ModoCreacionVistaMdi::Vista3dGeneral, "Vista 3D General de la Estructura", "MDI_MODO_3D_GEN");
        draw_cype_radio({grp_new.x + 12, grp_new.y + 46, 340, 20}, dlg.modo_creacion() == ModoCreacionVistaMdi::Vista3dParcialSeleccion, "Vista 3D Parcial (Elementos seleccionados)", "MDI_MODO_3D_PAR");
        draw_cype_radio({grp_new.x + 12, grp_new.y + 68, 340, 20}, dlg.modo_creacion() == ModoCreacionVistaMdi::Vista2dOrtogonalXY, "Vista 2D Ortogonal XY (Planta a cota Z)", "MDI_MODO_2D_XY");
        draw_cype_radio({grp_new.x + 12, grp_new.y + 90, 340, 20}, dlg.modo_creacion() == ModoCreacionVistaMdi::Vista2dOrtogonalXZ, "Vista 2D Ortogonal XZ (Pórtico en Y)", "MDI_MODO_2D_XZ");
        draw_cype_radio({grp_new.x + 12, grp_new.y + 112, 340, 20}, dlg.modo_creacion() == ModoCreacionVistaMdi::Vista2dOrtogonalYZ, "Vista 2D Ortogonal YZ (Pórtico en X)", "MDI_MODO_2D_YZ");
        draw_cype_radio({grp_new.x + 12, grp_new.y + 134, 340, 20}, dlg.modo_creacion() == ModoCreacionVistaMdi::Vista2dPlano3Puntos, "Vista 2D Plano Inclinado por 3 Puntos", "MDI_MODO_2D_3PT");
        draw_cype_radio({grp_new.x + 12, grp_new.y + 156, 340, 20}, dlg.modo_creacion() == ModoCreacionVistaMdi::Vista2dPortico2Nudos, "Vista 2D Pórtico Vertical entre 2 Nudos", "MDI_MODO_2D_PORT");

        DrawTextUtf8(hdc, {grp_new.x + 12, grp_new.y + 190, 356, 20},
                     "Título nueva vista: " + dlg.titulo_nueva_vista(),
                     {20, 48, 92}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
        DrawTextUtf8(hdc, {grp_new.x + 12, grp_new.y + 216, 356, 20},
                     "Cota / Coordenada plano ortogonal = " + FormatDoubleCompact(dlg.coordenada_plano_ortogonal_m(), 2) +
                     " m   |   Nudos pórtico: N" + std::to_string(dlg.nudo_portico_a_id()) + " - N" + std::to_string(dlg.nudo_portico_b_id()),
                     {40, 52, 70}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_button({grp_new.x + 12, grp_new.y + 250, 170, 26}, "+ Crear Vista Ahora", "MDI_BTN_CREATE_VIEW", true);

        // Columna derecha: Selector y gestor de ventanas MDI abiertas
        RectPx grp_list{mx + 406, my + 38, mw - 420, mh - 86};
        draw_cype_group_box(grp_list, "2. Ventanas MDI Abiertas (" + std::to_string(views.size()) + ")");
        int ry = grp_list.y + 26;
        for (std::size_t i = 0; i < views.size() && i < 8; ++i) {
            const auto& v = views[i];
            RectPx row{grp_list.x + 12, ry, grp_list.width - 24, 26};
            const bool is_sel = (i == dlg.selected_view_index());
            FillRectColor(hdc, row, is_sel ? RgbColor{220, 236, 255} : RgbColor{255, 255, 255});
            DrawBorderRect(hdc, row, is_sel ? RgbColor{36, 114, 200} : RgbColor{205, 210, 218});
            DrawTextUtf8(hdc, {row.x + 8, row.y, row.width - 16, row.height},
                         "[" + std::to_string(v.id) + "] " + v.title + " (" +
                         std::string(DialogoGestionVistasMdi::nombre_tipo_vista_mdi(v.type)) + ")" +
                         (v.id == ctx->app->mdi_manager().active_view_id() ? "  [ACTIVA]" : ""),
                         {20, 48, 92}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, is_sel ? ctx->font_bold : ctx->font_ui);
            ctx->hit_regions.push_back({row, "MDI_SEL_VIEW_" + std::to_string(i), v.title});
            ry += 30;
        }
        draw_cype_button({grp_list.x + 12, grp_list.y + grp_list.height - 68, 90, 24}, "Activar", "MDI_BTN_ACTIVATE");
        draw_cype_button({grp_list.x + 110, grp_list.y + grp_list.height - 68, 95, 24}, "Renombrar", "MDI_BTN_RENAME");
        draw_cype_button({grp_list.x + 212, grp_list.y + grp_list.height - 68, 90, 24}, "Cerrar Vista", "MDI_BTN_CLOSE");
        draw_cype_button({grp_list.x + 12, grp_list.y + grp_list.height - 36, 90, 24}, "Cascada", "MDI_BTN_CASCADE");
        draw_cype_button({grp_list.x + 110, grp_list.y + grp_list.height - 36, 110, 24}, "Mosaico Horiz.", "MDI_BTN_TILE_H");
        draw_cype_button({grp_list.x + 228, grp_list.y + grp_list.height - 36, 110, 24}, "Mosaico Vert.", "MDI_BTN_TILE_V");

        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar", "MODAL_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    }
    else if (ctx->app->active_modal_dialog() == ActiveModalDialog::PiezasAgrupacionesFlecha) {
        const auto& dlg = ctx->app->dlg_piezas_agrupaciones_flecha();
        const int mw = DialogoPiezasAgrupacionesFlecha::kWidthPx;
        const int mh = DialogoPiezasAgrupacionesFlecha::kHeightPx;
        const int mx = (win_w - mw) / 2;
        const int my = std::max(36, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, "Gestión de Piezas, Agrupaciones de Barras y Grupos de Flecha (compflecha.dll)");
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        draw_cype_button({mx + 14, my + 34, 240, 24}, "1. Piezas Continuas", "PAF_TAB_0", dlg.active_tab_index() == 0);
        draw_cype_button({mx + 262, my + 34, 250, 24}, "2. Agrupaciones de Barras", "PAF_TAB_1", dlg.active_tab_index() == 1);
        draw_cype_button({mx + 520, my + 34, 250, 24}, "3. Grupos de Flecha (ELS)", "PAF_TAB_2", dlg.active_tab_index() == 2);

        RectPx grp{mx + 14, my + 64, mw - 28, mh - 112};
        if (dlg.active_tab_index() == 0) {
            const auto& piezas = ctx->app->obra().estructura().piezas;
            draw_cype_group_box(grp, "Piezas Estructurales Continuas (" + std::to_string(piezas.size()) + ")");
            DrawTextUtf8(hdc, {grp.x + 14, grp.y + 26, grp.width - 28, 22},
                         dlg.ultimo_mensaje(), {20, 48, 92}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
            int ry = grp.y + 56;
            for (std::size_t i = 0; i < piezas.size() && i < 8; ++i) {
                const auto& pz = piezas[i];
                RectPx row{grp.x + 14, ry, grp.width - 28, 26};
                FillRectColor(hdc, row, (i == dlg.selected_pieza_index()) ? RgbColor{225, 238, 255} : RgbColor{255, 255, 255});
                DrawBorderRect(hdc, row, {205, 210, 218});
                DrawTextUtf8(hdc, {row.x + 10, row.y, row.width - 20, row.height},
                             "Pieza #" + std::to_string(pz.id) + " (" + pz.nombre + "): " +
                             std::to_string(pz.barra_ids.size()) + " barras  |  Extremos N" +
                             std::to_string(pz.nudo_extremo_inicial_id) + " -> N" + std::to_string(pz.nudo_extremo_final_id) +
                             "  |  Longitud total L = " + FormatDoubleCompact(pz.longitud_total_m, 2) + " m",
                             {20, 48, 92}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                ry += 30;
            }
            draw_cype_button({grp.x + 14, grp.y + grp.height - 34, 210, 24}, "+ Crear Pieza Continua", "PAF_BTN_CREATE_PIEZA", true);
            draw_cype_button({grp.x + 236, grp.y + grp.height - 34, 190, 24}, "Dividir Pieza Activa", "PAF_BTN_SPLIT_PIEZA");
        } else if (dlg.active_tab_index() == 1) {
            const auto& ags = ctx->app->obra().estructura().agrupaciones;
            draw_cype_group_box(grp, "Agrupaciones de Barras con Perfil y Dimensionamiento Común (" + std::to_string(ags.size()) + ")");
            DrawTextUtf8(hdc, {grp.x + 14, grp.y + 26, grp.width - 28, 22},
                         "Perfil común: " + dlg.perfil_agrupacion() + "   |   Material común: " + dlg.material_agrupacion() +
                         "   |   " + dlg.ultimo_mensaje(),
                         {20, 48, 92}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
            int ry = grp.y + 56;
            for (std::size_t i = 0; i < ags.size() && i < 8; ++i) {
                const auto& ag = ags[i];
                RectPx row{grp.x + 14, ry, grp.width - 28, 26};
                FillRectColor(hdc, row, (i == dlg.selected_agrupacion_index()) ? RgbColor{225, 238, 255} : RgbColor{255, 255, 255});
                DrawBorderRect(hdc, row, {205, 210, 218});
                DrawTextUtf8(hdc, {row.x + 10, row.y, row.width - 20, row.height},
                             "Agrupación #" + std::to_string(ag.id) + " (" + ag.nombre + "): " +
                             std::to_string(ag.barra_ids.size()) + " barras  |  Perfil = " +
                             ag.perfil_comun + "  |  Material = " + ag.material_comun,
                             {20, 48, 92}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                ry += 30;
            }
            draw_cype_button({grp.x + 14, grp.y + grp.height - 34, 200, 24}, "+ Agrupar Barras", "PAF_BTN_GROUP_BARS", true);
            draw_cype_button({grp.x + 224, grp.y + grp.height - 34, 200, 24}, "Desagrupar Activa", "PAF_BTN_UNGROUP_BARS");
        } else {
            const auto& gfs = ctx->app->obra().estructura().grupos_flecha;
            draw_cype_group_box(grp, "Grupos de Flecha Continuos Secantes/Tangentes (" + std::to_string(gfs.size()) + ")");
            DrawTextUtf8(hdc, {grp.x + 14, grp.y + 26, grp.width - 28, 22},
                         "Criterio: " + std::string(DialogoPiezasAgrupacionesFlecha::nombre_tipo_medicion_flecha(dlg.tipo_medicion_flecha())) +
                         "   |   Límite: L/" + FormatDoubleCompact(dlg.divisor_limite_flecha_l_n(), 0),
                         {20, 48, 92}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
            int ry = grp.y + 56;
            for (std::size_t i = 0; i < gfs.size() && i < 7; ++i) {
                const auto& gf = gfs[i];
                RectPx row{grp.x + 14, ry, grp.width - 28, 26};
                FillRectColor(hdc, row, (i == dlg.selected_grupo_flecha_index()) ? RgbColor{225, 238, 255} : RgbColor{255, 255, 255});
                DrawBorderRect(hdc, row, {205, 210, 218});
                DrawTextUtf8(hdc, {row.x + 10, row.y, row.width - 20, row.height},
                             "Grupo #" + std::to_string(gf.id) + " (" + gf.nombre + "): " +
                             std::to_string(gf.barra_ids.size()) + " barras  |  L_ref = " +
                             FormatDoubleCompact(gf.longitud_referencia_m, 2) + " m  |  " +
                             std::string(DialogoPiezasAgrupacionesFlecha::nombre_tipo_medicion_flecha(gf.tipo_medicion)),
                             {20, 48, 92}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                ry += 30;
            }
            draw_cype_button({grp.x + 14, grp.y + grp.height - 34, 190, 24}, "+ Crear Grupo Flecha", "PAF_BTN_CREATE_FLECHA", true);
            draw_cype_button({grp.x + 214, grp.y + grp.height - 34, 150, 24}, "Medición Secante", "PAF_BTN_FLECHA_SEC");
            draw_cype_button({grp.x + 372, grp.y + grp.height - 34, 150, 24}, "Medición Tangente", "PAF_BTN_FLECHA_TAN");
            draw_cype_button({grp.x + 530, grp.y + grp.height - 34, 210, 24}, "Comprobar Flecha Grupo", "PAF_BTN_CHECK_FLECHA");
        }
        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar", "MODAL_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    }
    else if (ctx->app->active_modal_dialog() == ActiveModalDialog::ConfiguradorListadosObra) {
        const auto& dlg = ctx->app->dlg_configurador_listados_obra();
        const int mw = DialogoConfiguradorListadosObra::kWidthPx;
        const int mh = DialogoConfiguradorListadosObra::kHeightPx;
        const int mx = (win_w - mw) / 2;
        const int my = std::max(36, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, "Configuración de Listados de Obra por Capítulos (Archivo_Listados — listados.dll / plalist.dll)");
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        // Columna izquierda: 12 capítulos seleccionables + botones de formato de exportación
        RectPx grp_caps{mx + 14, my + 36, 380, mh - 84};
        draw_cype_group_box(grp_caps, "Capítulos a Incluir en DocumentoListadoObra (" +
                            std::to_string(dlg.documento_actual().capitulos.size()) + "/12)");
        int cy = grp_caps.y + 24;
        for (std::size_t i = 0; i < dlg.capitulos_configurables().size(); ++i) {
            const auto& item = dlg.capitulos_configurables()[i];
            draw_cype_checkbox({grp_caps.x + 12, cy, grp_caps.width - 24, 20},
                               item.incluido,
                               item.codigo + ". " + item.titulo,
                               "LIST_TOGGLE_CAP_" + std::to_string(i));
            cy += 23;
        }
        draw_cype_button({grp_caps.x + 12, cy + 6, 170, 24}, "Marcar Todos (12)", "LIST_BTN_ALL_ON");
        draw_cype_button({grp_caps.x + 194, cy + 6, 170, 24}, "Desmarcar Todos", "LIST_BTN_ALL_OFF");

        const int fy = grp_caps.y + grp_caps.height - 64;
        draw_cype_button({grp_caps.x + 12, fy, 54, 24}, "PDF",  "LIST_EXP_PDF",  dlg.formato_activo() == io::FormatoExportacionListado::PDF);
        draw_cype_button({grp_caps.x + 72, fy, 58, 24}, "DOCX", "LIST_EXP_DOCX", dlg.formato_activo() == io::FormatoExportacionListado::DOCX_XML);
        draw_cype_button({grp_caps.x + 136, fy, 54, 24}, "RTF", "LIST_EXP_RTF",  dlg.formato_activo() == io::FormatoExportacionListado::RTF);
        draw_cype_button({grp_caps.x + 196, fy, 58, 24}, "HTML","LIST_EXP_HTML", dlg.formato_activo() == io::FormatoExportacionListado::HTML);
        draw_cype_button({grp_caps.x + 260, fy, 52, 24}, "TXT", "LIST_EXP_TXT",  dlg.formato_activo() == io::FormatoExportacionListado::TXT);
        draw_cype_button({grp_caps.x + 318, fy, 52, 24}, "CSV", "LIST_EXP_CSV",  dlg.formato_activo() == io::FormatoExportacionListado::CSV);

        // Columna derecha: Visor de previsualización del documento estructurado
        RectPx preview_rc{mx + 406, my + 44, mw - 420, mh - 94};
        FillRectColor(hdc, preview_rc, {255, 255, 255});
        DrawBorderRect(hdc, preview_rc, {40, 48, 64});
        DrawTextUtf8(hdc, {preview_rc.x + 10, preview_rc.y + 8, preview_rc.width - 20, preview_rc.height - 16},
                     dlg.texto_previsualizacion().substr(0, std::min<std::size_t>(2600, dlg.texto_previsualizacion().size())),
                     {20, 28, 42}, DT_LEFT | DT_TOP | DT_WORDBREAK, ctx->font_mono);

        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar", "MODAL_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    }
    else if (ctx->app->active_modal_dialog() == ActiveModalDialog::DiafragmasYLigaduras) {
        const auto& dlg = ctx->app->dlg_diafragmas_y_ligaduras();
        const auto& obra = ctx->app->obra();
        const int mw = DialogoDiafragmasYLigaduras::kWidthPx;
        const int mh = DialogoDiafragmasYLigaduras::kHeightPx;
        const int mx = (win_w - mw) / 2;
        const int my = std::max(36, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, "Diafragmas Rígidos de Planta y Ligaduras de Nudos (opc_diafragmas / Nudo_Ligaduras — calcesf.dll)");
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        draw_cype_button({mx + 14, my + 34, 280, 26}, "1. Diafragmas Rígidos de Planta", "DIAFLIG_TAB_0", dlg.active_tab_index() == 0);
        draw_cype_button({mx + 302, my + 34, 280, 26}, "2. Ligaduras de Desplazamiento", "DIAFLIG_TAB_1", dlg.active_tab_index() == 1);

        RectPx grp{mx + 14, my + 66, mw - 28, mh - 114};
        if (dlg.active_tab_index() == 0) {
            draw_cype_group_box(grp, "Diafragmas Rígidos de Planta (" + std::to_string(obra.estructura().diafragmas.size()) + ")");
            int ry = grp.y + 24;
            for (std::size_t i = 0; i < obra.estructura().diafragmas.size() && ry + 26 < grp.y + grp.height - 96; ++i) {
                const auto& d = obra.estructura().diafragmas[i];
                const bool sel = (i == dlg.selected_diafragma_index());
                RectPx rrc{grp.x + 14, ry, grp.width - 28, 24};
                FillRectColor(hdc, rrc, sel ? RgbColor{216, 234, 252} : RgbColor{255, 255, 255});
                DrawBorderRect(hdc, rrc, {190, 196, 206});
                DrawTextUtf8(hdc, {rrc.x + 8, rrc.y, rrc.width - 16, rrc.height},
                             "D" + std::to_string(d.id) + " | " + d.nombre + " | Z = " +
                             FormatDoubleCompact(d.cota_z_m) + " m | Nudos: " + std::to_string(d.nudo_ids.size()) +
                             (d.activo ? " [ACTIVO]" : " [INACTIVO]"),
                             {20, 28, 42}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                ctx->hit_regions.push_back({rrc, "DIAF_SEL_" + std::to_string(i), d.nombre});
                ry += 28;
            }
            const auto& cm = dlg.ultimo_centro_masas_rigidez();
            RectPx cm_rc{grp.x + 14, grp.y + grp.height - 88, grp.width - 28, 44};
            FillRectColor(hdc, cm_rc, {250, 252, 255});
            DrawBorderRect(hdc, cm_rc, {180, 190, 205});
            DrawTextUtf8(hdc, {cm_rc.x + 10, cm_rc.y + 4, cm_rc.width - 20, 36},
                         "Centro de Masas CM = (" + FormatDoubleCompact(cm.centro_masas_m.x) + ", " + FormatDoubleCompact(cm.centro_masas_m.y) + ") m | "
                         "Centro de Rigidez CR = (" + FormatDoubleCompact(cm.centro_rigidez_m.x) + ", " + FormatDoubleCompact(cm.centro_rigidez_m.y) + ") m | "
                         "Excentricidad (ex, ey) = (" + FormatDoubleCompact(cm.excentricidad_ex_m) + ", " + FormatDoubleCompact(cm.excentricidad_ey_m) + ") m",
                         {20, 48, 92}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);

            draw_cype_button({grp.x + 14, grp.y + grp.height - 34, 210, 24}, "Generar Automático por Plantas", "DIAF_BTN_GEN_AUTO", true);
            draw_cype_button({grp.x + 232, grp.y + grp.height - 34, 175, 24}, "+ Crear Diafragma en Z", "DIAF_BTN_CREATE");
            draw_cype_button({grp.x + 415, grp.y + grp.height - 34, 175, 24}, "Consultar CM y CR", "DIAF_BTN_CALC_CM");
            draw_cype_button({grp.x + 598, grp.y + grp.height - 34, 175, 24}, "Eliminar Diafragma", "DIAF_BTN_DELETE");
        } else {
            draw_cype_group_box(grp, "Ligaduras de Desplazamiento entre Nudos (" + std::to_string(obra.estructura().ligaduras.size()) + ")");
            int ry = grp.y + 24;
            for (std::size_t i = 0; i < obra.estructura().ligaduras.size() && ry + 26 < grp.y + grp.height - 84; ++i) {
                const auto& l = obra.estructura().ligaduras[i];
                const bool sel = (i == dlg.selected_ligadura_index());
                RectPx rrc{grp.x + 14, ry, grp.width - 28, 24};
                FillRectColor(hdc, rrc, sel ? RgbColor{216, 234, 252} : RgbColor{255, 255, 255});
                DrawBorderRect(hdc, rrc, {190, 196, 206});
                std::string comps;
                if (l.ligar_dx) comps += "dX ";
                if (l.ligar_dy) comps += "dY ";
                if (l.ligar_dz) comps += "dZ ";
                DrawTextUtf8(hdc, {rrc.x + 8, rrc.y, rrc.width - 16, rrc.height},
                             "L" + std::to_string(l.id) + " | " + l.nombre + " | Componentes: [" + comps + "] | Nudos acoplados: " +
                             std::to_string(l.nudo_ids.size()),
                             {20, 28, 42}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                ctx->hit_regions.push_back({rrc, "LIG_SEL_" + std::to_string(i), l.nombre});
                ry += 28;
            }
            const int cy = grp.y + grp.height - 72;
            draw_cype_checkbox({grp.x + 14, cy, 180, 22}, dlg.ligar_dx(), "Acoplar Desplazamiento dX", "LIG_CHK_DX");
            draw_cype_checkbox({grp.x + 210, cy, 180, 22}, dlg.ligar_dy(), "Acoplar Desplazamiento dY", "LIG_CHK_DY");
            draw_cype_checkbox({grp.x + 406, cy, 180, 22}, dlg.ligar_dz(), "Acoplar Desplazamiento dZ", "LIG_CHK_DZ");

            draw_cype_button({grp.x + 14, grp.y + grp.height - 34, 210, 24}, "+ Crear Ligadura (dX, dY, dZ)", "LIG_BTN_CREATE", true);
            draw_cype_button({grp.x + 234, grp.y + grp.height - 34, 195, 24}, "Borrar Ligadura Seleccionada", "LIG_BTN_DELETE");
        }
        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar", "MODAL_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    }
    else if (ctx->app->active_modal_dialog() == ActiveModalDialog::ComprobacionBarraDetallada) {
        const auto& dlg = ctx->app->dlg_comprobacion_barra_detallada();
        const int mw = DialogoComprobacionBarraDetallada::kWidthPx;
        const int mh = DialogoComprobacionBarraDetallada::kHeightPx;
        const int mx = (win_w - mw) / 2;
        const int my = std::max(36, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, "Comprobación ELU/ELS/Fuego por Barra, Selección en Serie y Listado Artículo por Artículo (compsec.dll)");
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        // Cabecera de navegación por barras
        const auto& cb = dlg.comprobacion_actual();
        const bool por_aprov = (dlg.criterio_orden_serie() == DialogoComprobacionBarraDetallada::CriterioOrdenTablaSerie::PorAprovechamiento);
        draw_cype_button({mx + 14, my + 32, 95, 24}, "< Barra Ant.", "CMPBAR_PREV_BAR");
        draw_cype_button({mx + 115, my + 32, 95, 24}, "Barra Sig. >", "CMPBAR_NEXT_BAR");
        DrawTextUtf8(hdc, {mx + 222, my + 32, 540, 24},
                     "Barra B" + std::to_string(dlg.barra_activa_id()) + " (" + cb.perfil_referencia + " — " + cb.material_referencia +
                     ") | Aprov. ELU = " + FormatDoubleCompact(cb.aprovechamiento_elu_max_pct) + "% | ELS = " +
                     FormatDoubleCompact(cb.aprovechamiento_els_max_pct) + "% | " + (cb.cumple_global ? "CUMPLE" : "NO CUMPLE"),
                     cb.cumple_global ? RgbColor{20, 110, 40} : RgbColor{185, 28, 28},
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
        draw_cype_button({mx + mw - 280, my + 32, 130, 24}, "Ordenar por Peso", "CMPBAR_SORT_PESO", !por_aprov);
        draw_cype_button({mx + mw - 144, my + 32, 130, 24}, "Ordenar Aprov.%", "CMPBAR_SORT_APROV", por_aprov);

        // Panel izquierdo superior: Tabla de perfiles de la serie
        RectPx grp_serie{mx + 14, my + 62, 470, 280};
        draw_cype_group_box(grp_serie, "Perfiles de la Serie " + cb.serie_perfil +
                            " (" + std::to_string(dlg.tabla_perfiles_serie().size()) + " perfiles)");
        int sy = grp_serie.y + 22;
        for (std::size_t i = 0; i < dlg.tabla_perfiles_serie().size() && sy + 20 < grp_serie.y + grp_serie.height - 6; ++i) {
            const auto& ev = dlg.tabla_perfiles_serie()[i];
            const bool sel = (i == dlg.selected_perfil_serie_index());
            const bool is_curr = (ev.perfil_referencia == cb.perfil_referencia);
            RectPx rrc{grp_serie.x + 10, sy, grp_serie.width - 20, 20};
            FillRectColor(hdc, rrc, sel ? RgbColor{216, 234, 252} : RgbColor{255, 255, 255});
            DrawBorderRect(hdc, rrc, {205, 210, 218});
            DrawTextUtf8(hdc, {rrc.x + 6, rrc.y, rrc.width - 12, rrc.height},
                         (is_curr ? "* " : "  ") + ev.perfil_referencia +
                         " | " + FormatDoubleCompact(ev.peso_kg_m) + " kg/m" +
                         " | ELU " + FormatDoubleCompact(ev.aprovechamiento_elu_pct) + "%" +
                         " | ELS " + FormatDoubleCompact(ev.aprovechamiento_els_pct) + "% " +
                         (ev.cumple_global ? "[OK]" : "[NO]"),
                         ev.cumple_global ? RgbColor{20, 90, 35} : RgbColor{175, 35, 35},
                         DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_mono);
            ctx->hit_regions.push_back({rrc, "CMPBAR_SEL_SERIE_" + std::to_string(i), ev.perfil_referencia});
            sy += 21;
        }

        // Panel izquierdo inferior: Desglose de artículos normativos
        RectPx grp_arts{mx + 14, my + 348, 470, mh - 398};
        draw_cype_group_box(grp_arts, "Comprobaciones Artículo por Artículo (" + std::to_string(cb.articulos.size()) + ")");
        int ay = grp_arts.y + 22;
        for (std::size_t i = 0; i < cb.articulos.size() && ay + 20 < grp_arts.y + grp_arts.height - 6; ++i) {
            const auto& art = cb.articulos[i];
            const bool sel = (i == dlg.selected_articulo_index());
            const bool ok_art = (art.estado != codes::EstadoArticuloComprobacion::NoCumple);
            RectPx rrc{grp_arts.x + 10, ay, grp_arts.width - 20, 20};
            FillRectColor(hdc, rrc, sel ? RgbColor{216, 234, 252} : RgbColor{255, 255, 255});
            DrawBorderRect(hdc, rrc, {205, 210, 218});
            DrawTextUtf8(hdc, {rrc.x + 6, rrc.y, rrc.width - 12, rrc.height},
                         "[" + art.codigo_id + "] " + art.titulo_comprobacion + " — " +
                         FormatDoubleCompact(art.aprovechamiento_pct) + "% " + (ok_art ? "[OK]" : "[NO]"),
                         ok_art ? RgbColor{20, 28, 42} : RgbColor{180, 28, 28},
                         DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
            ctx->hit_regions.push_back({rrc, "CMPBAR_SEL_ART_" + std::to_string(i), art.codigo_id});
            ay += 21;
        }

        // Panel derecho: Visor del listado justificado extenso con fórmulas y valores sustituidos
        RectPx preview_rc{mx + 496, my + 68, mw - 510, mh - 118};
        FillRectColor(hdc, preview_rc, {255, 255, 255});
        DrawBorderRect(hdc, preview_rc, {40, 48, 64});
        DrawTextUtf8(hdc, {preview_rc.x + 10, preview_rc.y + 8, preview_rc.width - 20, preview_rc.height - 16},
                     dlg.listado_justificado_texto().substr(0, std::min<std::size_t>(2600, dlg.listado_justificado_texto().size())),
                     {20, 28, 42}, DT_LEFT | DT_TOP | DT_WORDBREAK, ctx->font_mono);

        draw_cype_checkbox({mx + 14, my + mh - 36, 235, 22}, dlg.aplicar_a_agrupacion(),
                           "Aplicar a toda la Agrupación", "CMPBAR_CHK_AGRUP");
        draw_cype_button({mx + 258, my + mh - 36, 210, 24}, "Asignar Perfil Seleccionado", "CMPBAR_BTN_ASSIGN_SEL", true);
        draw_cype_button({mx + 476, my + mh - 36, 190, 24}, "Asignar Perfil Óptimo", "CMPBAR_BTN_ASSIGN_OPT");
        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar", "MODAL_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    }
    else if (ctx->app->active_modal_dialog() == ActiveModalDialog::BimServerCenter) {
        const auto& dlg = ctx->app->dlg_bim_server_center();
        const int mw = DialogoBimServerCenter::kWidthPx;
        const int mh = DialogoBimServerCenter::kHeightPx;
        const int mx = (win_w - mw) / 2;
        const int my = std::max(36, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, "BIMserver.center — Vinculación, Sincronización y Exportación OpenBIM (bimcenter.dll / bimifc.dll)");
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        RectPx grp_proj{mx + 14, my + 36, mw - 28, 130};
        draw_cype_group_box(grp_proj, "Proyecto OpenBIM y Modelo Iniciador IFC (" +
                            std::string(dlg.vinculado_a_proyecto_bim() ? "VINCULADO: " + dlg.proyecto_activo_id() : "DESVINCULADO") + ")");
        DrawTextUtf8(hdc, {grp_proj.x + 14, grp_proj.y + 24, grp_proj.width - 28, 22},
                     "Proyecto Activo: " + dlg.nombre_proyecto_bim() + " [" + dlg.proyecto_activo_id() + "] | Iniciador: " + dlg.ruta_ifc_iniciador(),
                     {20, 38, 82}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
        DrawTextUtf8(hdc, {grp_proj.x + 14, grp_proj.y + 48, grp_proj.width - 28, 20},
                     "Directorio Local OpenBIM: " + dlg.directorio_exportacion().string(),
                     {50, 56, 68}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
        draw_cype_button({grp_proj.x + 14, grp_proj.y + 84, 195, 26}, "+ Crear Nuevo Proyecto BIM", "BIM_BTN_NEW_PROJ");
        draw_cype_button({grp_proj.x + 218, grp_proj.y + 84, 195, 26}, "Vincular Iniciador IFC", "BIM_BTN_VINCULAR", !dlg.vinculado_a_proyecto_bim());
        draw_cype_button({grp_proj.x + 422, grp_proj.y + 84, 195, 26}, "Desvincular Proyecto BIM", "BIM_BTN_DESVINCULAR");
        draw_cype_button({grp_proj.x + 626, grp_proj.y + 84, 215, 26}, "Actualizar Aportaciones", "BIM_BTN_ACTUALIZAR", true);

        RectPx grp_ap{mx + 14, my + 174, mw - 28, 220};
        draw_cype_group_box(grp_ap, "Aportaciones en el Proyecto BIMserver.center (" + std::to_string(dlg.aportaciones_proyecto().size()) + ")");
        int ay = grp_ap.y + 24;
        for (std::size_t i = 0; i < dlg.aportaciones_proyecto().size() && ay + 28 < grp_ap.y + grp_ap.height - 10; ++i) {
            const auto& ap = dlg.aportaciones_proyecto()[i];
            RectPx rrc{grp_ap.x + 14, ay, grp_ap.width - 28, 26};
            FillRectColor(hdc, rrc, RgbColor{255, 255, 255});
            DrawBorderRect(hdc, rrc, {190, 196, 206});
            DrawTextUtf8(hdc, {rrc.x + 8, rrc.y, rrc.width - 16, rrc.height},
                         ap.id_aportacion + " | " + ap.nombre_aplicacion + " (" + ap.disciplina + ") | " +
                         ap.fichero_ifc + " | " + (!ap.tiene_cambios_pendientes ? "[SINCRONIZADA]" : "[CAMBIOS PENDIENTES]"),
                         !ap.tiene_cambios_pendientes ? RgbColor{20, 95, 40} : RgbColor{180, 95, 15},
                         DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
            ay += 30;
        }

        RectPx grp_exp{mx + 14, my + 402, mw - 28, mh - 452};
        draw_cype_group_box(grp_exp, "Opciones del Paquete de Compartición OpenBIM (exportar_bim)");
        draw_cype_checkbox({grp_exp.x + 14, grp_exp.y + 26, 250, 22},
                           dlg.version_esquema_ifc() == io::VersionEsquemaIfc::IFC4_ADD2_TC1,
                           "Esquema IFC4 ADD2 TC1 (o IFC2x3)", "BIM_CHK_IFC4");
        draw_cype_checkbox({grp_exp.x + 280, grp_exp.y + 26, 250, 22},
                           dlg.incluir_modelo_3d_gltf(), "Incluir Modelo 3D glTF 2.0 (.gltf)", "BIM_CHK_GLTF");
        draw_cype_checkbox({grp_exp.x + 546, grp_exp.y + 26, 280, 22},
                           dlg.incluir_memoria_calculo_pdf(), "Incluir Memoria de Cálculo (.pdf)", "BIM_CHK_PDF");
        DrawTextUtf8(hdc, {grp_exp.x + 14, grp_exp.y + 58, grp_exp.width - 28, 42},
                     "Estado OpenBIM: " + dlg.ultimo_mensaje(),
                     {20, 48, 92}, DT_LEFT | DT_TOP | DT_WORDBREAK, ctx->font_ui);

        draw_cype_button({mx + 14, my + mh - 36, 250, 24}, "Exportar y Compartir Paquete BIM", "BIM_BTN_EXPORTAR", true);
        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar", "MODAL_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    }
    else if (ctx->app->active_modal_dialog() == ActiveModalDialog::HipotesisYCombinaciones) {
        const auto& dlg = ctx->app->dlg_hipotesis_y_combinaciones();
        const int mw = DialogoHipotesisYCombinaciones::kWidthPx;
        const int mh = DialogoHipotesisYCombinaciones::kHeightPx;
        const int mx = (win_w - mw) / 2;
        const int my = std::max(36, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, "Hipótesis de Carga Adicionales, Simultaneidad y Combinaciones ELU/ELS (ghipocal.dll / sestlim.dll / combs.dll)");
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        draw_cype_button({mx + 14, my + 34, 310, 26}, "1. Hipótesis de Carga y Simultaneidad", "HIPCMB_TAB_0", dlg.active_tab_index() == 0);
        draw_cype_button({mx + 332, my + 34, 340, 26}, "2. Generador y Visor de Combinaciones Normativas", "HIPCMB_TAB_1", dlg.active_tab_index() == 1);

        RectPx grp{mx + 14, my + 66, mw - 28, mh - 114};
        if (dlg.active_tab_index() == 0) {
            draw_cype_group_box(grp, "Hipótesis de Carga de la Obra (" + std::to_string(dlg.hipotesis().size()) + ")");
            int ry = grp.y + 24;
            for (std::size_t i = 0; i < dlg.hipotesis().size() && ry + 25 < grp.y + grp.height - 96; ++i) {
                const auto& h = dlg.hipotesis()[i];
                const bool sel = (i == dlg.selected_hipotesis_index());
                RectPx rrc{grp.x + 14, ry, grp.width - 28, 24};
                FillRectColor(hdc, rrc, sel ? RgbColor{216, 234, 252} : RgbColor{255, 255, 255});
                DrawBorderRect(hdc, rrc, {190, 196, 206});
                DrawTextUtf8(hdc, {rrc.x + 8, rrc.y, rrc.width - 16, rrc.height},
                             "[" + std::to_string(h.id) + "] " + h.codigo + " — " + h.descripcion +
                             " | Nat: " + std::string(DialogoHipotesisYCombinaciones::nombre_naturaleza(h.naturaleza)) +
                             " | Disp: " + std::string(DialogoHipotesisYCombinaciones::nombre_disposicion(h.disposicion)) +
                             " | ψ0=" + FormatDoubleCompact(h.psi_0, 2) +
                             ", ψ1=" + FormatDoubleCompact(h.psi_1, 2) +
                             ", ψ2=" + FormatDoubleCompact(h.psi_2, 2),
                             {20, 28, 42}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                ctx->hit_regions.push_back({rrc, "HIPCMB_SEL_HIP_" + std::to_string(i), h.codigo});
                ry += 27;
            }
            const int by = grp.y + grp.height - 70;
            draw_cype_button({grp.x + 14, by, 130, 24}, "+ Sobrecarga (Q)", "HIPCMB_ADD_Q", true);
            draw_cype_button({grp.x + 150, by, 120, 24}, "+ Viento (Qv)", "HIPCMB_ADD_V");
            draw_cype_button({grp.x + 276, by, 120, 24}, "+ Nieve (Qn)", "HIPCMB_ADD_N");
            draw_cype_button({grp.x + 402, by, 120, 24}, "+ Sismo (E)", "HIPCMB_ADD_S");
            draw_cype_button({grp.x + 528, by, 135, 24}, "+ Temperatura (T)", "HIPCMB_ADD_T");
            draw_cype_button({grp.x + 669, by, 135, 24}, "+ Accidental (A)", "HIPCMB_ADD_A");

            draw_cype_button({grp.x + 14, grp.y + grp.height - 34, 155, 24}, "Disp: Simultánea", "HIPCMB_DISP_SIM",
                             dlg.borrador_disposicion() == codes::DisposicionHipotesis::Simultanea);
            draw_cype_button({grp.x + 177, grp.y + grp.height - 34, 155, 24}, "Disp: Compatible", "HIPCMB_DISP_COMP",
                             dlg.borrador_disposicion() == codes::DisposicionHipotesis::Compatible);
            draw_cype_button({grp.x + 340, grp.y + grp.height - 34, 165, 24}, "Disp: Incompatible", "HIPCMB_DISP_INC",
                             dlg.borrador_disposicion() == codes::DisposicionHipotesis::Incompatible);
            draw_cype_button({grp.x + 515, grp.y + grp.height - 34, 175, 24}, "Eliminar Hipótesis", "HIPCMB_DEL_HIP");
        } else {
            const auto combs = dlg.combinaciones_filtradas();
            draw_cype_group_box(grp, "Combinaciones Explícitas ELU / ELS Generadas (" + std::to_string(combs.size()) + ")");
            draw_cype_button({grp.x + 14, grp.y + 22, 130, 22}, "Todas (" + std::to_string(dlg.todas_las_combinaciones().size()) + ")",
                             "HIPCMB_FILT_ALL", !dlg.filtro_situacion_activo());
            draw_cype_button({grp.x + 150, grp.y + 22, 145, 22}, "ELU Persistente", "HIPCMB_FILT_ELU",
                             dlg.filtro_situacion_activo() && dlg.situacion_filtro() == codes::SituacionProyecto::ELU_PersistenteTransitoria);
            draw_cype_button({grp.x + 301, grp.y + 22, 130, 22}, "ELU Sísmica", "HIPCMB_FILT_SIS",
                             dlg.filtro_situacion_activo() && dlg.situacion_filtro() == codes::SituacionProyecto::ELU_Sismica);
            draw_cype_button({grp.x + 437, grp.y + 22, 130, 22}, "ELU Incendio", "HIPCMB_FILT_FUE",
                             dlg.filtro_situacion_activo() && dlg.situacion_filtro() == codes::SituacionProyecto::ELU_Incendio);
            draw_cype_button({grp.x + 573, grp.y + 22, 140, 22}, "ELS Característica", "HIPCMB_FILT_ELS_C",
                             dlg.filtro_situacion_activo() && dlg.situacion_filtro() == codes::SituacionProyecto::ELS_Caracteristica);
            draw_cype_button({grp.x + 719, grp.y + 22, 155, 22}, "ELS Cuasipermanente", "HIPCMB_FILT_ELS_QP",
                             dlg.filtro_situacion_activo() && dlg.situacion_filtro() == codes::SituacionProyecto::ELS_Cuasipermanente);

            int ry = grp.y + 52;
            for (std::size_t i = 0; i < combs.size() && ry + 22 < grp.y + grp.height - 40; ++i) {
                const auto& c = combs[i];
                const bool sel = (i == dlg.selected_combinacion_index());
                RectPx rrc{grp.x + 14, ry, grp.width - 28, 21};
                FillRectColor(hdc, rrc, sel ? RgbColor{216, 234, 252} : RgbColor{255, 255, 255});
                DrawBorderRect(hdc, rrc, {205, 210, 218});
                DrawTextUtf8(hdc, {rrc.x + 6, rrc.y, rrc.width - 12, rrc.height},
                             "#" + std::to_string(c.id) + " [" +
                             std::string(DialogoHipotesisYCombinaciones::nombre_situacion_proyecto(c.situacion)) +
                             "]  " + c.nombre_formula,
                             {20, 28, 42}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_mono);
                ctx->hit_regions.push_back({rrc, "HIPCMB_SEL_CMB_" + std::to_string(i), c.nombre_formula});
                ry += 22;
            }
            draw_cype_button({grp.x + 14, grp.y + grp.height - 32, 235, 24}, "Regenerar Combinaciones Normativas", "HIPCMB_REGEN", true);
        }
        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar", "MODAL_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    }
    else if (ctx->app->active_modal_dialog() == ActiveModalDialog::PlantillasDxfYEscalasCargas) {
        const auto& dlg = ctx->app->dlg_plantillas_dxf_y_escalas_cargas();
        const int mw = DialogoPlantillasDxfYEscalasCargas::kWidthPx;
        const int mh = DialogoPlantillasDxfYEscalasCargas::kHeightPx;
        const int mx = (win_w - mw) / 2;
        const int my = std::max(36, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, "Plantillas DXF/DWG 2D/3D de Referencia y Escalas/Visibilidad de Cargas (dxflib.dll / Carga_escalas)");
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        draw_cype_button({mx + 14, my + 34, 330, 26}, "1. Plantillas DXF/DWG de Referencia en Lienzo 3D", "DXFCAR_TAB_0", dlg.active_tab_index() == 0);
        draw_cype_button({mx + 352, my + 34, 330, 26}, "2. Escalas y Visibilidad de Cargas en Vista 3D", "DXFCAR_TAB_1", dlg.active_tab_index() == 1);

        RectPx grp{mx + 14, my + 66, mw - 28, mh - 114};
        if (dlg.active_tab_index() == 0) {
            draw_cype_group_box(grp, "Gestor de Plantillas DXF/DWG Importadas (" + std::to_string(dlg.plantillas().size()) + ")");
            int ry = grp.y + 24;
            for (std::size_t i = 0; i < dlg.plantillas().size() && ry + 26 < grp.y + 180; ++i) {
                const auto& p = dlg.plantillas()[i];
                const bool sel = (i == dlg.selected_plantilla_index());
                RectPx rrc{grp.x + 14, ry, grp.width - 28, 24};
                FillRectColor(hdc, rrc, sel ? RgbColor{216, 234, 252} : RgbColor{255, 255, 255});
                DrawBorderRect(hdc, rrc, {190, 196, 206});
                DrawTextUtf8(hdc, {rrc.x + 8, rrc.y, rrc.width - 16, rrc.height},
                             "DXF #" + std::to_string(p.id) + " | " + p.nombre + " (" + p.ruta_fichero + ")" +
                             " | Z=" + FormatDoubleCompact(p.cota_z_elevacion_m, 2) + " m" +
                             " | (dX,dY)=(" + FormatDoubleCompact(p.desplazamiento_dx_m, 2) + "," + FormatDoubleCompact(p.desplazamiento_dy_m, 2) + ") m" +
                             " | Esc=" + FormatDoubleCompact(p.factor_escala, 2) +
                             " | Rot=" + FormatDoubleCompact(p.rotacion_planta_deg, 1) + "° " +
                             (p.visible ? "[VISIBLE]" : "[OCULTA]"),
                             {20, 28, 42}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                ctx->hit_regions.push_back({rrc, "DXFCAR_SEL_PLT_" + std::to_string(i), p.nombre});
                ry += 28;
            }
            if (!dlg.plantillas().empty() && dlg.selected_plantilla_index() < dlg.plantillas().size()) {
                const auto& pl = dlg.plantillas()[dlg.selected_plantilla_index()];
                int ly = grp.y + 195;
                DrawTextUtf8(hdc, {grp.x + 14, ly, 420, 20}, "Capas DXF de la plantilla seleccionada:",
                             {20, 48, 92}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
                ly += 24;
                for (std::size_t li = 0; li < pl.capas.size() && ly + 22 < grp.y + grp.height - 68; ++li) {
                    const auto& lyr = pl.capas[li];
                    draw_cype_checkbox({grp.x + 20, ly, 360, 20}, lyr.visible,
                                       "Capa DXF: " + lyr.name + " (" + (lyr.visible ? "Visible" : "Oculta") + ")",
                                       "DXFCAR_TOGGLE_LYR_" + std::to_string(li));
                    ly += 23;
                }
            }
            draw_cype_checkbox({grp.x + 14, grp.y + grp.height - 64, 380, 22}, dlg.captura_snap_plantilla_dxf(),
                               "Activar Captura Snap sobre Vértices e Intersecciones DXF", "DXFCAR_CHK_SNAP");
            draw_cype_button({grp.x + 14, grp.y + grp.height - 34, 210, 24}, "+ Importar Nueva Plantilla DXF", "DXFCAR_BTN_ADD_DXF", true);
            draw_cype_button({grp.x + 234, grp.y + grp.height - 34, 175, 24}, "Elevar Cota Z (+3.0 m)", "DXFCAR_BTN_Z_UP");
            draw_cype_button({grp.x + 418, grp.y + grp.height - 34, 175, 24}, "Eliminar Plantilla", "DXFCAR_BTN_DEL_DXF");
        } else {
            const auto& vis = dlg.config_visualizacion_cargas();
            const auto& flt = dlg.filtro_tipos_carga();
            draw_cype_group_box(grp, "Configuración de Hipótesis Vista, Filtro por Tipo y Escalas de Cargas 3D");
            DrawTextUtf8(hdc, {grp.x + 14, grp.y + 28, grp.width - 28, 24},
                         "Hipótesis activa en vista 3D: ID " + std::to_string(vis.hipotesis_activa_vista_id) +
                         "   |   Cargas visibles en hipótesis activa: " +
                         std::to_string(dlg.contar_cargas_visibles_en_hipotesis_activa(ctx->app->obra())),
                         {20, 48, 92}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
            draw_cype_button({grp.x + 14, grp.y + 58, 230, 24}, "Cambiar Hipótesis en Vista >>", "DXFCAR_NEXT_HIP", true);
            draw_cype_checkbox({grp.x + 260, grp.y + 60, 220, 22}, vis.mostrar_cargas_visibles,
                               "Mostrar Cargas en Vista 3D", "DXFCAR_CHK_VIS");
            draw_cype_checkbox({grp.x + 495, grp.y + 60, 250, 22}, vis.mostrar_valores_numericos,
                               "Mostrar Valores Numéricos (kN)", "DXFCAR_CHK_VALS");

            int fy = grp.y + 104;
            draw_cype_checkbox({grp.x + 14, fy, 260, 22}, flt.mostrar_cargas_puntuales_nudos, "Filtro: Cargas Puntuales en Nudos", "DXFCAR_FLT_PUNT");
            draw_cype_checkbox({grp.x + 290, fy, 260, 22}, flt.mostrar_cargas_lineales_barras, "Filtro: Cargas Lineales en Barras", "DXFCAR_FLT_LIN");
            draw_cype_checkbox({grp.x + 566, fy, 270, 22}, flt.mostrar_cargas_superficiales_panyos, "Filtro: Cargas Superficiales Paños", "DXFCAR_FLT_SUP");
            fy += 28;
            draw_cype_checkbox({grp.x + 14, fy, 260, 22}, flt.mostrar_cargas_laminas, "Filtro: Cargas sobre Láminas MEF", "DXFCAR_FLT_LAM");
            draw_cype_checkbox({grp.x + 290, fy, 260, 22}, flt.mostrar_cargas_termicas, "Filtro: Cargas Térmicas (ΔT)", "DXFCAR_FLT_TERM");

            DrawTextUtf8(hdc, {grp.x + 14, grp.y + 185, grp.width - 28, 24},
                         "Factores de Escala Visual: Puntuales = " + FormatDoubleCompact(vis.escala_cargas_puntuales, 2) +
                         "x  |  Lineales = " + FormatDoubleCompact(vis.escala_cargas_lineales, 2) +
                         "x  |  Superficiales = " + FormatDoubleCompact(vis.escala_cargas_superficiales, 2) +
                         "x  |  Térmicas = " + FormatDoubleCompact(vis.escala_cargas_termicas, 2) + "x",
                         {20, 28, 42}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
            draw_cype_button({grp.x + 14, grp.y + 220, 175, 24}, "Escalas x1.50 (Ampliar)", "DXFCAR_ESC_UP");
            draw_cype_button({grp.x + 198, grp.y + 220, 175, 24}, "Escalas x1.00 (Normal)", "DXFCAR_ESC_RST");
        }
        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar", "MODAL_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    }
    else if (ctx->app->active_modal_dialog() == ActiveModalDialog::AnalisisModalYPandeoGlobal) {
        const auto& dlg = ctx->app->dlg_analisis_modal_y_pandeo_global();
        const int mw = DialogoAnalisisModalYPandeoGlobal::kWidthPx;
        const int mh = DialogoAnalisisModalYPandeoGlobal::kHeightPx;
        const int mx = (win_w - mw) / 2;
        const int my = std::max(36, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, "Análisis Sísmico Dinámico Modal Espectral y Estabilidad Global / Pandeo Lineal (sismocal.dll / cyopensees.dll)");
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        draw_cype_button({mx + 14, my + 34, 340, 26}, "1. Sismo Dinámico Modal Espectral (CQC / SRSS)", "MODPAN_TAB_0", dlg.active_tab_index() == 0);
        draw_cype_button({mx + 362, my + 34, 360, 26}, "2. Estabilidad Global y Pandeo Lineal (λ_cr — EC3/CTE)", "MODPAN_TAB_1", dlg.active_tab_index() == 1);

        RectPx grp{mx + 14, my + 66, mw - 28, mh - 114};
        if (dlg.active_tab_index() == 0) {
            const auto& rm = dlg.resultado_modal();
            draw_cype_group_box(grp, "Espectro de Cálculo Sd(T), Modos de Vibración, Masas Participativas y Cortante Basal");

            // Gráfica GDI del espectro de diseño Sd(T)
            RectPx plot_rc{grp.x + 14, grp.y + 24, 360, 190};
            FillRectColor(hdc, plot_rc, {255, 255, 255});
            DrawBorderRect(hdc, plot_rc, {30, 58, 138});
            DrawTextUtf8(hdc, {plot_rc.x + 8, plot_rc.y + 4, plot_rc.width - 16, 18},
                         "Espectro de Cálculo Sd(T) [g] vs Periodo T [s]",
                         {20, 48, 92}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
            const auto& spec_pts = dlg.curva_espectro_sd();
            if (spec_pts.size() >= 2) {
                double max_a = 0.10;
                double max_t = 4.0;
                for (const auto& sp : spec_pts) {
                    max_a = std::max(max_a, sp.aceleracion_g);
                    max_t = std::max(max_t, sp.periodo_s);
                }
                HPEN pen_spec = CreatePen(PS_SOLID, 2, RGB(220, 38, 38));
                HGDIOBJ old_p = SelectObject(hdc, pen_spec);
                for (std::size_t i = 0; i < spec_pts.size(); ++i) {
                    const int px = plot_rc.x + 28 + static_cast<int>((spec_pts[i].periodo_s / max_t) * (plot_rc.width - 42));
                    const int py = plot_rc.bottom() - 22 - static_cast<int>((spec_pts[i].aceleracion_g / max_a) * (plot_rc.height - 48));
                    if (i == 0) MoveToEx(hdc, px, py, nullptr);
                    else LineTo(hdc, px, py);
                }
                SelectObject(hdc, old_p);
                DeleteObject(pen_spec);
            }

            // Resumen de Masa Acumulada (>= 90%) y Cortante Basal CQC/SRSS
            RectPx sum_rc{grp.x + 386, grp.y + 24, grp.width - 400, 190};
            FillRectColor(hdc, sum_rc, {250, 252, 255});
            DrawBorderRect(hdc, sum_rc, {180, 190, 205});
            DrawTextUtf8(hdc, {sum_rc.x + 10, sum_rc.y + 8, sum_rc.width - 20, 22},
                         "Combinación Modal: " + std::string(dlg.metodo_combinacion_modal() == solver::MetodoCombinacionModal::CQC ? "CQC (Der Kiureghian)" : "SRSS") +
                         " | ξ = " + FormatDoubleCompact(dlg.amortiguamiento_xi() * 100.0, 1) + "% | Masa Total = " +
                         FormatDoubleCompact(rm.masa_total_estructura_ton, 2) + " t",
                         {20, 48, 92}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
            DrawTextUtf8(hdc, {sum_rc.x + 10, sum_rc.y + 36, sum_rc.width - 20, 22},
                         "Masa Participativa Acumulada: Mx = " + FormatDoubleCompact(rm.suma_porcentaje_masa_x, 1) +
                         "% | My = " + FormatDoubleCompact(rm.suma_porcentaje_masa_y, 1) +
                         "% | Mz = " + FormatDoubleCompact(rm.suma_porcentaje_masa_z, 1) + "% -> " +
                         (rm.cumple_masa_participativa_90pct ? "[CUMPLE >= 90%]" : "[< 90%]"),
                         rm.cumple_masa_participativa_90pct ? RgbColor{20, 110, 40} : RgbColor{185, 80, 20},
                         DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
            DrawTextUtf8(hdc, {sum_rc.x + 10, sum_rc.y + 64, sum_rc.width - 20, 22},
                         "Cortante Basal Dinámico: V_base,x = " + FormatDoubleCompact(rm.cortante_basal_dinamico_x_kn, 2) +
                         " kN (V_est,min = " + FormatDoubleCompact(rm.cortante_basal_estatico_minimo_x_kn, 2) +
                         " kN, f_esc,x = " + FormatDoubleCompact(rm.factor_escala_cortante_basal_x, 2) + ")",
                         {20, 28, 42}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
            DrawTextUtf8(hdc, {sum_rc.x + 10, sum_rc.y + 88, sum_rc.width - 20, 22},
                         "Cortante Basal Dinámico: V_base,y = " + FormatDoubleCompact(rm.cortante_basal_dinamico_y_kn, 2) +
                         " kN (V_est,min = " + FormatDoubleCompact(rm.cortante_basal_estatico_minimo_y_kn, 2) +
                         " kN, f_esc,y = " + FormatDoubleCompact(rm.factor_escala_cortante_basal_y, 2) + ")",
                         {20, 28, 42}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);

            draw_cype_button({sum_rc.x + 10, sum_rc.y + 150, 130, 24}, "Método CQC", "MODPAN_BTN_CQC",
                             dlg.metodo_combinacion_modal() == solver::MetodoCombinacionModal::CQC);
            draw_cype_button({sum_rc.x + 148, sum_rc.y + 150, 130, 24}, "Método SRSS", "MODPAN_BTN_SRSS",
                             dlg.metodo_combinacion_modal() == solver::MetodoCombinacionModal::SRSS);
            draw_cype_button({sum_rc.x + 286, sum_rc.y + 150, 210, 24}, "Ver Deformada Modo en 3D", "MODPAN_VIEW_VIB_3D", true);

            // Tabla de modos de vibración
            int ry = grp.y + 224;
            for (std::size_t i = 0; i < rm.modos.size() && ry + 22 < grp.y + grp.height - 10; ++i) {
                const auto& m = rm.modos[i];
                const bool sel = (i == dlg.selected_modo_vibracion_index());
                RectPx rrc{grp.x + 14, ry, grp.width - 28, 21};
                FillRectColor(hdc, rrc, sel ? RgbColor{216, 234, 252} : RgbColor{255, 255, 255});
                DrawBorderRect(hdc, rrc, {205, 210, 218});
                const double ac_x = (i < dlg.masa_acumulada_x_por_modo().size()) ? dlg.masa_acumulada_x_por_modo()[i] : m.porcentaje_masa_x;
                const double ac_y = (i < dlg.masa_acumulada_y_por_modo().size()) ? dlg.masa_acumulada_y_por_modo()[i] : m.porcentaje_masa_y;
                DrawTextUtf8(hdc, {rrc.x + 6, rrc.y, rrc.width - 12, rrc.height},
                             "Modo #" + std::to_string(m.modo_index) +
                             " | T=" + FormatDoubleCompact(m.periodo_s, 3) + " s" +
                             " | f=" + FormatDoubleCompact(m.frecuencia_hz, 2) + " Hz" +
                             " | ω=" + FormatDoubleCompact(m.omega_rad_s, 2) + " rad/s" +
                             " | Mx=" + FormatDoubleCompact(m.porcentaje_masa_x, 1) + "% (Σ=" + FormatDoubleCompact(ac_x, 1) + "%)" +
                             " | My=" + FormatDoubleCompact(m.porcentaje_masa_y, 1) + "% (Σ=" + FormatDoubleCompact(ac_y, 1) + "%)" +
                             " | Vx=" + FormatDoubleCompact(m.cortante_basal_x_kn, 1) + " kN",
                             {20, 28, 42}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_mono);
                ctx->hit_regions.push_back({rrc, "MODPAN_SEL_VIB_" + std::to_string(i), "Modo " + std::to_string(m.modo_index)});
                ry += 22;
            }
        } else {
            const auto& rp = dlg.resultado_pandeo();
            const auto& cl = dlg.clasificacion_estabilidad();
            draw_cype_group_box(grp, "Factores de Carga Crítica de Pandeo Lineal (λ_cr) y Clasificación de 2.º Orden (EC3 / CTE DB SE-A)");
            DrawTextUtf8(hdc, {grp.x + 14, grp.y + 28, grp.width - 28, 24},
                         "Factor Crítico Mínimo: λ_cr,1 = " + FormatDoubleCompact(rp.lambda_cr_minimo, 2) +
                         "   |   Clasificación: " + cl.clasificacion_normativa,
                         cl.requiere_analisis_segundo_orden ? RgbColor{185, 28, 28} : RgbColor{20, 110, 40},
                         DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
            DrawTextUtf8(hdc, {grp.x + 14, grp.y + 54, grp.width - 28, 22},
                         "Factor de amplificación k_amp = 1/(1 - 1/λ_cr) = " + FormatDoubleCompact(cl.factor_amplificacion_sway_k_amp, 3) +
                         "   |   " + cl.recomendacion_ingenieria,
                         {20, 48, 92}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);

            int ry = grp.y + 90;
            for (std::size_t i = 0; i < rp.modos_pandeo.size() && ry + 26 < grp.y + grp.height - 54; ++i) {
                const auto& mp = rp.modos_pandeo[i];
                const bool sel = (i == dlg.selected_modo_pandeo_index());
                RectPx rrc{grp.x + 14, ry, grp.width - 28, 25};
                FillRectColor(hdc, rrc, sel ? RgbColor{216, 234, 252} : RgbColor{255, 255, 255});
                DrawBorderRect(hdc, rrc, {190, 196, 206});
                DrawTextUtf8(hdc, {rrc.x + 8, rrc.y, rrc.width - 16, rrc.height},
                             "Modo de Pandeo #" + std::to_string(mp.modo_index) +
                             "  |  Factor de Carga Crítica λ_cr = " + FormatDoubleCompact(mp.factor_carga_critica_lambda_cr, 3) +
                             "  |  Criterio EC3 (λ_cr < 10): " +
                             (mp.pandeo_relevante ? "[TRASLACIONAL — EXIGE 2.º ORDEN]" : "[INTRASLACIONAL — 1.er ORDEN SUFICIENTE]"),
                             mp.pandeo_relevante ? RgbColor{180, 35, 35} : RgbColor{20, 95, 40},
                             DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_mono);
                ctx->hit_regions.push_back({rrc, "MODPAN_SEL_PAN_" + std::to_string(i), "Modo Pandeo " + std::to_string(mp.modo_index)});
                ry += 29;
            }
            draw_cype_button({grp.x + 14, grp.y + grp.height - 36, 260, 26}, "Activar Deformada Modo Pandeo en 3D", "MODPAN_VIEW_PAN_3D", true);
        }
        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar", "MODAL_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    }
    else if (ctx->app->active_modal_dialog() == ActiveModalDialog::AnalisisNoLinealYPandeoBarras) {
        const auto& dlg = ctx->app->dlg_analisis_no_lineal_y_pandeo_barras();
        const int mw = DialogoAnalisisNoLinealYPandeoBarras::kWidthPx;
        const int mh = DialogoAnalisisNoLinealYPandeoBarras::kHeightPx;
        const int mx = (win_w - mw) / 2;
        const int my = std::max(36, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, "Análisis No Lineal (P-Delta / Tirantes / Levantamiento) y Coeficientes de Pandeo por Barras (combsanl.dll / elements.dll)");
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        draw_cype_button({mx + 14, my + 34, 295, 26}, "1. Combinaciones No Lineales y P-Delta", "ANLPAN_TAB_0", dlg.active_tab_index() == 0);
        draw_cype_button({mx + 315, my + 34, 290, 26}, "2. Grupos de Análisis de Pandeo", "ANLPAN_TAB_1", dlg.active_tab_index() == 1);
        draw_cype_button({mx + 611, my + 34, 325, 26}, "3. Asignación Automática β_xy, β_xz (Wood)", "ANLPAN_TAB_2", dlg.active_tab_index() == 2);

        RectPx grp{mx + 14, my + 66, mw - 28, mh - 114};
        if (dlg.active_tab_index() == 0) {
            draw_cype_group_box(grp, "Combinaciones No Lineales Activas (" + std::to_string(dlg.combinaciones_no_lineales().size()) +
                                ") — Tolerancia = " + FormatDoubleCompact(dlg.tolerancia_relativa_anl(), 5) +
                                " | Máx. Iter. = " + std::to_string(dlg.max_iteraciones_anl()) +
                                " | γ_z,max = " + FormatDoubleCompact(dlg.gamma_z_maximo_obtenido(), 3));
            draw_cype_button({grp.x + 14, grp.y + 22, 240, 24}, "Activar Todas ANL", "ANLPAN_BTN_SELALL", true);
            draw_cype_button({grp.x + 264, grp.y + 22, 260, 24}, "Desactivar Todas ANL", "ANLPAN_BTN_CLEARALL");

            int ry = grp.y + 54;
            for (std::size_t i = 0; i < dlg.combinaciones_no_lineales().size() && ry + 22 < grp.y + 235; ++i) {
                const auto& c = dlg.combinaciones_no_lineales()[i];
                const bool sel = (i == dlg.selected_combinacion_index());
                RectPx rrc{grp.x + 14, ry, grp.width - 28, 21};
                FillRectColor(hdc, rrc, sel ? RgbColor{216, 234, 252} : RgbColor{255, 255, 255});
                DrawBorderRect(hdc, rrc, {200, 206, 216});
                DrawTextUtf8(hdc, {rrc.x + 6, rrc.y, rrc.width - 12, rrc.height},
                             std::string(c.activa_para_calculo ? "[X] " : "[ ] ") + "#" + std::to_string(c.id) +
                             " | " + c.nombre_formula,
                             c.activa_para_calculo ? RgbColor{20, 48, 92} : RgbColor{110, 116, 128},
                             DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_mono);
                ctx->hit_regions.push_back({rrc, "ANLPAN_TOG_CMB_" + std::to_string(i), c.nombre_formula});
                ry += 22;
            }

            RectPx res_rc{grp.x + 14, grp.y + 242, grp.width - 28, grp.height - 290};
            draw_cype_group_box(res_rc, "Resultados Iterativos P-Δ (γ_z) y Estado de Tirantes / Apoyos (" +
                                std::to_string(dlg.resultados_anl().size()) + " combinaciones)");
            int r2y = res_rc.y + 24;
            for (std::size_t i = 0; i < dlg.resultados_anl().size() && r2y + 21 < res_rc.y + res_rc.height - 8; ++i) {
                const auto& fr = dlg.resultados_anl()[i];
                const bool ok_conv = fr.converged_pdelta && fr.converged_no_lineal && !fr.estructura_inestable;
                DrawTextUtf8(hdc, {res_rc.x + 10, r2y, res_rc.width - 20, 20},
                             "#" + std::to_string(fr.combinacion_id) + " | Iter PΔ=" + std::to_string(fr.iteraciones_pdelta) +
                             " | γ_z=" + FormatDoubleCompact(fr.indice_estabilidad_gamma_z, 3) +
                             " | u_max=" + FormatDoubleCompact(fr.desplazamiento_maximo_mm, 2) + " mm" +
                             " | Tirantes inact.=" + std::to_string(fr.tirantes_desactivados_por_compresion.size()) +
                             " | Apoyos desp.=" + std::to_string(fr.apoyos_levantados_sin_contacto.size()) +
                             (fr.requiere_segundo_orden ? " | [EXIGE 2.º ORDEN]" : " | [ESTABLE 1.er ORDEN]"),
                             ok_conv ? RgbColor{20, 95, 40} : RgbColor{180, 35, 35},
                             DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_mono);
                r2y += 21;
            }
            draw_cype_button({grp.x + 14, grp.y + grp.height - 38, 285, 26},
                             "Ejecutar Análisis No Lineal y P-Delta en Vivo", "ANLPAN_RUN_ANL", true);
        } else if (dlg.active_tab_index() == 1) {
            draw_cype_group_box(grp, "Grupos y Combinaciones de Análisis de Pandeo Lineal (" +
                                std::to_string(dlg.grupos_pandeo().size()) + " grupos)");
            int ry = grp.y + 26;
            for (std::size_t i = 0; i < dlg.grupos_pandeo().size() && ry + 30 < grp.y + grp.height - 84; ++i) {
                const auto& g = dlg.grupos_pandeo()[i];
                const bool sel = (i == dlg.selected_grupo_pandeo_index());
                RectPx rrc{grp.x + 14, ry, grp.width - 28, 28};
                FillRectColor(hdc, rrc, sel ? RgbColor{216, 234, 252} : RgbColor{255, 255, 255});
                DrawBorderRect(hdc, rrc, {190, 196, 206});
                DrawTextUtf8(hdc, {rrc.x + 8, rrc.y, rrc.width - 16, rrc.height},
                             "Grupo #" + std::to_string(g.id) + " [" + g.nombre + "] | Barras: " +
                             (g.incluye_modelo_completo ? "Todas" : std::to_string(g.barra_ids.size())) +
                             " | Modos: " + std::to_string(g.num_modos_pandeo) +
                             " | λ_cr,min = " + FormatDoubleCompact(g.lambda_cr_minimo, 3),
                             {20, 28, 42}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                ctx->hit_regions.push_back({rrc, "ANLPAN_SEL_GRP_" + std::to_string(i), g.nombre});
                ry += 32;
            }
            DrawTextUtf8(hdc, {grp.x + 14, grp.y + grp.height - 72, grp.width - 28, 22},
                         dlg.ultimo_mensaje(), {20, 48, 92}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
            draw_cype_button({grp.x + 14, grp.y + grp.height - 38, 230, 26}, "+ Nuevo Grupo de Pandeo", "ANLPAN_ADD_GRP");
            draw_cype_button({grp.x + 252, grp.y + grp.height - 38, 170, 26}, "Eliminar Grupo", "ANLPAN_DEL_GRP");
            draw_cype_button({grp.x + 430, grp.y + grp.height - 38, 280, 26}, "Calcular Autovalores λ_cr del Grupo", "ANLPAN_RUN_GRP", true);
        } else {
            draw_cype_group_box(grp, "Asignación Automática de Coeficientes de Pandeo β_xy, β_xz (Fórmulas de Wood / elements.dll)");
            draw_cype_checkbox({grp.x + 14, grp.y + 24, 270, 22}, dlg.estructura_traslacional_xy(),
                               "Plano XY Traslacional (Sway)", "ANLPAN_CHK_SWAY_XY");
            draw_cype_checkbox({grp.x + 294, grp.y + 24, 270, 22}, dlg.estructura_traslacional_xz(),
                               "Plano XZ Traslacional (Sway)", "ANLPAN_CHK_SWAY_XZ");
            draw_cype_checkbox({grp.x + 574, grp.y + 24, 300, 22}, dlg.aplicar_solo_a_seleccion(),
                               "Aplicar sólo a barras seleccionadas", "ANLPAN_CHK_ONLY_SEL");

            int ry = grp.y + 56;
            for (std::size_t i = 0; i < dlg.tabla_comparativa_betas().size() && ry + 21 < grp.y + grp.height - 46; ++i) {
                const auto& fb = dlg.tabla_comparativa_betas()[i];
                RectPx rrc{grp.x + 14, ry, grp.width - 28, 20};
                FillRectColor(hdc, rrc, RgbColor{255, 255, 255});
                DrawBorderRect(hdc, rrc, {205, 210, 218});
                DrawTextUtf8(hdc, {rrc.x + 6, rrc.y, rrc.width - 12, rrc.height},
                             fb.referencia_barra + " (" + fb.perfil + ", L=" + FormatDoubleCompact(fb.longitud_m, 2) +
                             " m) | β_xy: " + FormatDoubleCompact(fb.beta_xy_actual, 2) + " -> " +
                             FormatDoubleCompact(fb.beta_xy_wood_propuesto, 2) + " (Lk=" + FormatDoubleCompact(fb.lk_xy_propuesto_m, 2) +
                             " m) | β_xz: " + FormatDoubleCompact(fb.beta_xz_actual, 2) + " -> " +
                             FormatDoubleCompact(fb.beta_xz_wood_propuesto, 2) + " (Lk=" + FormatDoubleCompact(fb.lk_xz_propuesto_m, 2) + " m)",
                             {20, 28, 42}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_mono);
                ry += 21;
            }
            draw_cype_button({grp.x + 14, grp.y + grp.height - 38, 240, 26}, "Recalcular Tabla Wood", "ANLPAN_RECALC_WOOD");
            draw_cype_button({grp.x + 262, grp.y + grp.height - 38, 290, 26}, "Asignar Coeficientes β a la Obra", "ANLPAN_APPLY_BETAS", true);
        }

        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar", "MODAL_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    }
    else if (ctx->app->active_modal_dialog() == ActiveModalDialog::VisorIncidenciasYEmpresillado) {
        const auto& dlg = ctx->app->dlg_visor_incidencias_y_empresillado();
        const int mw = DialogoVisorIncidenciasYEmpresillado::kWidthPx;
        const int mh = DialogoVisorIncidenciasYEmpresillado::kHeightPx;
        const int mx = (win_w - mw) / 2;
        const int my = std::max(36, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, "Visor Global de Incidencias/Errores de Cálculo y Dimensionamiento de Empresillado (gestcomp.dll / piezamet.dll)");
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        draw_cype_button({mx + 14, my + 34, 440, 26},
                         "1. Visor Global de Incidencias (" + std::to_string(dlg.total_errores_no_cumple()) + " errores, " +
                         std::to_string(dlg.total_avisos()) + " avisos)",
                         "VISINC_TAB_0", dlg.active_tab_index() == 0);
        draw_cype_button({mx + 462, my + 34, 450, 26},
                         "2. Comprobación y Dimensionamiento de Empresillado (piezamet.dll)",
                         "VISINC_TAB_1", dlg.active_tab_index() == 1);

        RectPx grp{mx + 14, my + 66, mw - 28, mh - 114};
        if (dlg.active_tab_index() == 0) {
            const auto incs = dlg.incidencias_filtradas();
            draw_cype_group_box(grp, "Incidencias Filtradas (" + std::to_string(incs.size()) + " de " +
                                std::to_string(dlg.todas_las_incidencias().size()) + " elementos auditados)");
            draw_cype_button({grp.x + 14, grp.y + 22, 95, 22}, "Todos", "VISINC_FLT_ALL",
                             dlg.filtro_subsistema() == SubsistemaIncidenciaCalculo::Todos);
            draw_cype_button({grp.x + 115, grp.y + 22, 130, 22}, "Barras ELU/ELS", "VISINC_FLT_BAR",
                             dlg.filtro_subsistema() == SubsistemaIncidenciaCalculo::BarrasEluElsFuego);
            draw_cype_button({grp.x + 251, grp.y + 22, 145, 22}, "Pilares/Vigas H.A.", "VISINC_FLT_HA",
                             dlg.filtro_subsistema() == SubsistemaIncidenciaCalculo::PilaresYVigasHormigon);
            draw_cype_button({grp.x + 402, grp.y + 22, 150, 22}, "Uniones / Placas", "VISINC_FLT_UNI",
                             dlg.filtro_subsistema() == SubsistemaIncidenciaCalculo::UnionesYPlacasAnclaje);
            draw_cype_button({grp.x + 558, grp.y + 22, 125, 22}, "Cimentación", "VISINC_FLT_CIM",
                             dlg.filtro_subsistema() == SubsistemaIncidenciaCalculo::Cimentacion);
            draw_cype_checkbox({grp.x + 696, grp.y + 22, 220, 22},
                               dlg.filtro_severidad() == SeveridadIncidenciaCalculo::ErrorNoCumple,
                               "Sólo Errores (No Cumplen)", "VISINC_CHK_ERRS");

            int ry = grp.y + 52;
            for (std::size_t i = 0; i < incs.size() && ry + 23 < grp.y + grp.height - 84; ++i) {
                const auto& it = incs[i];
                const bool sel = (i == dlg.selected_incidencia_index());
                RectPx rrc{grp.x + 14, ry, grp.width - 28, 22};
                FillRectColor(hdc, rrc, sel ? RgbColor{216, 234, 252} : RgbColor{255, 255, 255});
                DrawBorderRect(hdc, rrc, {200, 206, 216});
                RgbColor col_txt{20, 95, 40};
                if (it.severidad == SeveridadIncidenciaCalculo::ErrorNoCumple) col_txt = {185, 28, 28};
                else if (it.severidad == SeveridadIncidenciaCalculo::Aviso) col_txt = {180, 95, 15};
                DrawTextUtf8(hdc, {rrc.x + 6, rrc.y, rrc.width - 12, rrc.height},
                             "[" + std::string(DialogoVisorIncidenciasYEmpresillado::nombre_severidad(it.severidad)) + "] " +
                             std::string(DialogoVisorIncidenciasYEmpresillado::nombre_subsistema(it.subsistema)) + " | " +
                             it.referencia_elemento + " (" + FormatDoubleCompact(it.aprovechamiento_pct, 1) + "%) — " +
                             it.descripcion_detallada,
                             col_txt, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_mono);
                ctx->hit_regions.push_back({rrc, "VISINC_SEL_" + std::to_string(i), it.referencia_elemento});
                ry += 23;
            }

            if (const auto sel_inc = dlg.incidencia_seleccionada(); sel_inc.has_value()) {
                DrawTextUtf8(hdc, {grp.x + 14, grp.y + grp.height - 74, grp.width - 28, 24},
                             "Seleccionado: " + sel_inc->referencia_elemento + " [" + sel_inc->articulo_o_criterio +
                             "] — " + sel_inc->descripcion_detallada,
                             {20, 48, 92}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
            }
            draw_cype_button({grp.x + 14, grp.y + grp.height - 40, 220, 26}, "Resaltar / Enfocar en 3D", "VISINC_BTN_FOCUS3D");
            draw_cype_button({grp.x + 242, grp.y + grp.height - 40, 250, 26}, "Abrir Comprobación Detallada", "VISINC_BTN_JUMP", true);
            draw_cype_button({grp.x + 500, grp.y + grp.height - 40, 310, 26}, "Redimensionar Óptimo Elementos con Fallo", "VISINC_BTN_AUTORESIZE", true);
        } else {
            const auto& re = dlg.resultado_empresillado();
            draw_cype_group_box(grp, "Cálculo Normativo de Empresillado en Perfiles Compuestos (CTE DB SE-A §6.3.2.5 / EN 1993-1-1 §6.4.3)");
            draw_cype_button({grp.x + 14, grp.y + 24, 110, 24}, "< Barra Ant.", "VISINC_EMP_PREV");
            draw_cype_button({grp.x + 130, grp.y + 24, 110, 24}, "Barra Sig. >", "VISINC_EMP_NEXT");
            DrawTextUtf8(hdc, {grp.x + 252, grp.y + 24, grp.width - 266, 24},
                         re.referencia_barra + " (" + re.perfil_cordon + ") | L=" + FormatDoubleCompact(re.longitud_barra_m, 2) +
                         " m | N_Ed=" + FormatDoubleCompact(re.axil_compresion_ned_kn, 1) + " kN | " +
                         std::to_string(re.num_presillas_por_cara) + " presillas/cara (paso a=" +
                         FormatDoubleCompact(re.paso_entre_presillas_a_m, 2) + " m) -> " +
                         (re.cumple_global ? "[CUMPLE]" : "[NO CUMPLE]"),
                         re.cumple_global ? RgbColor{20, 110, 40} : RgbColor{185, 28, 28},
                         DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);

            draw_cype_button({grp.x + 14, grp.y + 56, 155, 24}, "- Tramos (m)", "VISINC_EMP_M_DEC");
            draw_cype_button({grp.x + 175, grp.y + 56, 155, 24}, "+ Tramos (m)", "VISINC_EMP_M_INC");
            draw_cype_button({grp.x + 338, grp.y + 56, 175, 24}, "+ Espesor Presilla tp", "VISINC_EMP_TP_INC");
            draw_cype_button({grp.x + 521, grp.y + 56, 175, 24}, "+ Garganta Sold. aw", "VISINC_EMP_AW_INC");
            draw_cype_button({grp.x + 704, grp.y + 56, 200, 24}, "Dimensionar Óptimo", "VISINC_EMP_OPTIMO", true);

            RectPx box_txt{grp.x + 14, grp.y + 90, grp.width - 28, grp.height - 140};
            FillRectColor(hdc, box_txt, {255, 255, 255});
            DrawBorderRect(hdc, box_txt, {40, 48, 64});
            DrawTextUtf8(hdc, {box_txt.x + 10, box_txt.y + 8, box_txt.width - 20, box_txt.height - 16},
                         re.listado_justificado, {20, 28, 42}, DT_LEFT | DT_TOP | DT_WORDBREAK, ctx->font_mono);

            draw_cype_button({grp.x + 14, grp.y + grp.height - 40, 270, 26},
                             "Aplicar Empresillado a la Barra en Obra", "VISINC_EMP_APPLY", true);
        }

        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar", "MODAL_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    }
    else if (ctx->app->active_modal_dialog() == ActiveModalDialog::OpcionesUnionesYEncepadosPilotes) {
        const auto& dlg = ctx->app->dlg_opciones_uniones_y_encepados_pilotes();
        const int mw = DialogoOpcionesUnionesYEncepadosPilotes::kWidthPx;
        const int mh = DialogoOpcionesUnionesYEncepadosPilotes::kHeightPx;
        const int mx = (win_w - mw) / 2;
        const int my = std::max(36, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 240, 240});
        draw_cype_title_bar(mrc, "Opciones/Agrupación/Búsqueda de Uniones y Editor Avanzado de Encepados sobre Pilotes/Micropilotes (uniones.dll / encepado.dll)");
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        draw_cype_button({mx + 14, my + 34, 445, 26},
                         "1. Opciones de Cálculo, Agrupación y Buscador de Uniones",
                         "UNIENC_TAB_0", dlg.active_tab_index() == 0);
        draw_cype_button({mx + 467, my + 34, 465, 26},
                         "2. Editor Avanzado de Encepados (1..9 Pilotes/Micropilotes) y Vigas",
                         "UNIENC_TAB_1", dlg.active_tab_index() == 1);

        RectPx grp{mx + 14, my + 66, mw - 28, mh - 114};
        if (dlg.active_tab_index() == 0) {
            const auto& op = dlg.opciones_uniones();
            draw_cype_group_box(grp, "Criterios de Tornillería, Rigidizadores, Rigidez Rotacional Sj y Agrupación (" +
                                std::to_string(dlg.resumen_grupos_uniones().size()) + " grupos)");
            draw_cype_checkbox({grp.x + 14, grp.y + 24, 245, 22}, op.preferir_uniones_atornilladas,
                               "Preferir Uniones Atornilladas", "UNIENC_CHK_ATORN");
            draw_cype_checkbox({grp.x + 268, grp.y + 24, 245, 22}, op.emplear_tornillos_pretensados,
                               "Tornillos Pretensados (HV 10.9)", "UNIENC_CHK_PRET");
            draw_cype_checkbox({grp.x + 522, grp.y + 24, 380, 22}, op.transferir_automaticamente_rigideces_sj_al_modelo,
                               "Transferir Rigideces Sj al Modelo Matricial", "UNIENC_CHK_SJ");

            draw_cype_checkbox({grp.x + 14, grp.y + 50, 255, 22}, op.disponer_rigidizadores_alma_pilar,
                               "Disponer Rigidizadores en Alma", "UNIENC_CHK_RIG");
            draw_cype_checkbox({grp.x + 278, grp.y + 50, 285, 22}, op.disponer_cartelas_en_alero_y_cumbrera,
                               "Disponer Cartelas en Alero/Cumbrera", "UNIENC_CHK_CART");
            draw_cype_button({grp.x + 575, grp.y + 48, 165, 24},
                             "Tornillo: " + op.diametro_defecto_ordinarios + " (" +
                             std::string(DialogoOpcionesUnionesYEncepadosPilotes::nombre_clase_tornillo(op.clase_tornillos_ordinarios)) + ")",
                             "UNIENC_CYC_BOLT");
            draw_cype_button({grp.x + 748, grp.y + 48, 168, 24}, "Regenerar Uniones", "UNIENC_BTN_REGEN", true);

            // Buscador y agrupación
            draw_cype_button({grp.x + 14, grp.y + 82, 185, 24}, "Agrupar por Tipología", "UNIENC_BTN_GROUP", true);
            draw_cype_button({grp.x + 206, grp.y + 82, 160, 24}, "Desagrupar Todas", "UNIENC_BTN_UNGROUP");
            draw_cype_checkbox({grp.x + 378, grp.y + 83, 210, 22}, dlg.filtrar_solo_no_cumplen(),
                               "Filtrar sólo con fallo", "UNIENC_CHK_FAILS");
            draw_cype_button({grp.x + 598, grp.y + 82, 318, 24},
                             dlg.filtro_tipologia_activo()
                                 ? ("Filtro Tipología: " + std::string(DialogoOpcionesUnionesYEncepadosPilotes::nombre_tipologia_union(dlg.tipologia_buscada())))
                                 : "Filtro Tipología: Todas (clic para ciclar)",
                             "UNIENC_CYC_TIP");

            const auto encontradas = dlg.buscar_uniones(ctx->app->last_connections());
            int ry = grp.y + 116;
            for (std::size_t i = 0; i < encontradas.size() && ry + 22 < grp.y + grp.height - 14; ++i) {
                const auto& u = encontradas[i];
                const bool sel = (i == dlg.selected_union_busqueda_index());
                RectPx rrc{grp.x + 14, ry, grp.width - 28, 21};
                FillRectColor(hdc, rrc, sel ? RgbColor{216, 234, 252} : RgbColor{255, 255, 255});
                DrawBorderRect(hdc, rrc, {200, 206, 216});
                DrawTextUtf8(hdc, {rrc.x + 6, rrc.y, rrc.width - 12, rrc.height},
                             u.referencia + " (Nudo N" + std::to_string(u.nudo_id) + ", Grupo G" + std::to_string(u.grupo_union_id) +
                             ") | " + std::string(DialogoOpcionesUnionesYEncepadosPilotes::nombre_tipologia_union(u.tipologia)) +
                             " | η=" + FormatDoubleCompact(u.aprovechamiento_max_pct, 1) + "% " +
                             (u.cumple_global ? "[CUMPLE]" : "[NO CUMPLE]"),
                             u.cumple_global ? RgbColor{20, 95, 40} : RgbColor{185, 28, 28},
                             DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_mono);
                ctx->hit_regions.push_back({rrc, "UNIENC_SEL_UNI_" + std::to_string(i), u.referencia});
                ry += 22;
            }
        } else {
            const auto& enc = dlg.encepado_borrador();
            const auto& res = dlg.resultado_encepado();
            const auto& vg = dlg.viga_asociada();
            const auto& rvg = dlg.resultado_viga_asociada();
            draw_cype_group_box(grp, "Encepado " + enc.referencia + " sobre " + std::to_string(enc.pilotes.size()) +
                                " Pilotes/Micropilotes (" + enc.pilote_catalogo.codigo + ") — Bielas y Tirantes (compencep.dll)");

            draw_cype_button({grp.x + 14, grp.y + 24, 110, 24}, "< Encep. Ant.", "UNIENC_ENC_PREV");
            draw_cype_button({grp.x + 130, grp.y + 24, 110, 24}, "Encep. Sig. >", "UNIENC_ENC_NEXT");
            draw_cype_button({grp.x + 248, grp.y + 24, 125, 24}, "- Pilotes (1..9)", "UNIENC_PIL_DEC");
            draw_cype_button({grp.x + 379, grp.y + 24, 125, 24}, "+ Pilotes (1..9)", "UNIENC_PIL_INC");
            draw_cype_button({grp.x + 510, grp.y + 24, 195, 24},
                             enc.pilote_catalogo.forma == foundation::FormaPilote::MicropiloteTubular
                                 ? "Tipo: Micropilote Tubular"
                                 : (enc.pilote_catalogo.forma == foundation::FormaPilote::CuadradoPrefabricado
                                        ? "Tipo: Prefabricado H.A."
                                        : "Tipo: Pilote In Situ"),
                             "UNIENC_CYC_FORMA");
            draw_cype_button({grp.x + 711, grp.y + 24, 205, 24}, "Dimensionar Encepado + Viga", "UNIENC_BTN_DIM_ENC", true);

            // Esquema gráfico GDI en Planta y Alzado con Modelo de Bielas y Tirantes (1..9 pilotes)
            RectPx canvas_rc{grp.x + 14, grp.y + 56, 430, grp.height - 70};
            FillRectColor(hdc, canvas_rc, {252, 253, 255});
            DrawBorderRect(hdc, canvas_rc, {150, 162, 180});
            DrawTextUtf8(hdc, {canvas_rc.x + 8, canvas_rc.y + 4, canvas_rc.width - 16, 18},
                         "Planta (arriba) y Alzado Bielas-Tirantes (abajo) — " +
                         FormatDoubleCompact(enc.ancho_x_m, 2) + "x" + FormatDoubleCompact(enc.ancho_y_m, 2) +
                         "x" + FormatDoubleCompact(enc.canto_m, 2) + " m",
                         {20, 48, 92}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);

            // Dibujo en Planta de 1..9 pilotes
            const int plan_cx = canvas_rc.x + canvas_rc.width / 2;
            const int plan_cy = canvas_rc.y + 115;
            const double scale_px = std::min(150.0 / std::max(0.8, enc.ancho_x_m), 110.0 / std::max(0.8, enc.ancho_y_m));
            const int pw_px = std::max(44, static_cast<int>(enc.ancho_x_m * scale_px));
            const int ph_px = std::max(44, static_cast<int>(enc.ancho_y_m * scale_px));
            RectPx cap_plan{plan_cx - pw_px / 2, plan_cy - ph_px / 2, pw_px, ph_px};
            FillRectColor(hdc, cap_plan, {226, 232, 240});
            DrawBorderRect(hdc, cap_plan, {51, 65, 85});
            // Soporte central
            FillRectColor(hdc, {plan_cx - 9, plan_cy - 9, 18, 18}, {71, 85, 105});
            for (const auto& pil : enc.pilotes) {
                const int px = plan_cx + static_cast<int>(pil.coord_relativa_m.x * scale_px);
                const int py = plan_cy - static_cast<int>(pil.coord_relativa_m.y * scale_px);
                const int rad = std::max(6, static_cast<int>(0.5 * enc.pilote_catalogo.diametro_o_lado_m * scale_px));
                HBRUSH br_p = CreateSolidBrush(enc.pilote_catalogo.forma == foundation::FormaPilote::MicropiloteTubular
                                                   ? RGB(14, 116, 144) : RGB(100, 116, 139));
                HGDIOBJ old_b = SelectObject(hdc, br_p);
                Ellipse(hdc, px - rad, py - rad, px + rad, py + rad);
                SelectObject(hdc, old_b);
                DeleteObject(br_p);
            }

            // Dibujo en Alzado con Bielas Comprimidas (naranja/rojo) y Tirante Principal Inferior (azul)
            const int elev_top = canvas_rc.y + 225;
            const int elev_h = std::clamp(static_cast<int>(enc.canto_m * 62.0), 38, 80);
            RectPx cap_elev{plan_cx - pw_px / 2, elev_top, pw_px, elev_h};
            FillRectColor(hdc, cap_elev, {226, 232, 240});
            DrawBorderRect(hdc, cap_elev, {51, 65, 85});
            // Arranque de pilar superior
            FillRectColor(hdc, {plan_cx - 11, elev_top - 22, 22, 22}, {71, 85, 105});
            // Tirante inferior (azul)
            HPEN pen_tie = CreatePen(PS_SOLID, 3, RGB(29, 78, 216));
            HGDIOBJ old_p = SelectObject(hdc, pen_tie);
            MoveToEx(hdc, cap_elev.x + 8, cap_elev.bottom() - 7, nullptr);
            LineTo(hdc, cap_elev.right() - 8, cap_elev.bottom() - 7);
            SelectObject(hdc, old_p);
            DeleteObject(pen_tie);
            // Bielas comprimidas y fustes de pilotes en alzado
            HPEN pen_strut = CreatePen(PS_DASH, 2, RGB(194, 65, 12));
            old_p = SelectObject(hdc, pen_strut);
            for (const auto& pil : enc.pilotes) {
                const int px = plan_cx + static_cast<int>(pil.coord_relativa_m.x * scale_px);
                MoveToEx(hdc, plan_cx, elev_top + 6, nullptr);
                LineTo(hdc, px, cap_elev.bottom() - 7);
                FillRectColor(hdc, {px - 5, cap_elev.bottom(), 10, 48}, {100, 116, 139});
            }
            SelectObject(hdc, old_p);
            DeleteObject(pen_strut);

            // Panel derecho: Comprobación geotécnica + Bielas y Tirantes + Viga Centradora/Atado
            RectPx info_rc{grp.x + 456, grp.y + 56, grp.width - 470, grp.height - 70};
            FillRectColor(hdc, info_rc, {255, 255, 255});
            DrawBorderRect(hdc, info_rc, {150, 162, 180});
            std::ostringstream oss_e;
            oss_e << std::fixed << std::setprecision(2);
            oss_e << "1. GEOTECNIA PILOTES (" << enc.pilotes.size() << " x " << enc.pilote_catalogo.codigo << "):\n"
                  << "   N_max,serv = " << res.axil_max_pilote_pers_kn << " / " << res.capacidad_pilote_pers_kn
                  << " kN (" << std::setprecision(1) << (res.aprovechamiento_pilotes * 100.0) << "%) -> "
                  << (res.cumple_capacidad_pilotes ? "CUMPLE" : "NO CUMPLE") << "\n\n"
                  << std::setprecision(2)
                  << "2. MODELO DE BIELAS Y TIRANTES (θ = " << std::setprecision(1) << res.angulo_biela_comprimida_deg << "°):\n"
                  << std::setprecision(2)
                  << "   Tirante ppal: " << enc.num_barras_tirante_ppal << "Ø" << static_cast<int>(enc.diametro_tirante_ppal_mm)
                  << " (As=" << enc.area_tirante_dispuesta_cm2 << " cm2) | Td=" << res.traccion_tirante_ed_kn
                  << " / " << res.capacidad_tirante_rd_kn << " kN (" << std::setprecision(1)
                  << (res.aprovechamiento_tirante * 100.0) << "%)\n"
                  << std::setprecision(2)
                  << "   Biela nodal: σ_c=" << res.tension_biela_nodal_ed_mpa << " / " << res.tension_biela_nodal_rd_mpa
                  << " MPa (" << std::setprecision(1) << (res.aprovechamiento_biela_comprimida * 100.0) << "%)\n"
                  << "   Cercos vert.: " << enc.num_ramas_cercos << " ramas Ø" << static_cast<int>(enc.diametro_cercos_verticales_mm)
                  << " c/" << static_cast<int>(std::round(enc.separacion_cercos_m * 100.0)) << " cm\n\n"
                  << "3. VIGA ASOCIADA (" << vg.referencia << " — " << vg.seccion_armado.codigo << "):\n"
                  << "   Sup " << vg.seccion_armado.num_barras_sup << "Ø" << static_cast<int>(vg.seccion_armado.diametro_sup_mm)
                  << " | Inf " << vg.seccion_armado.num_barras_inf << "Ø" << static_cast<int>(vg.seccion_armado.diametro_inf_mm)
                  << " | η_viga = " << (rvg.aprovechamiento_maximo * 100.0) << "% -> "
                  << (rvg.cumple_global ? "CUMPLE" : "NO CUMPLE");
            DrawTextUtf8(hdc, {info_rc.x + 10, info_rc.y + 10, info_rc.width - 20, info_rc.height - 52},
                         oss_e.str(), {20, 28, 42}, DT_LEFT | DT_TOP | DT_WORDBREAK, ctx->font_mono);

            draw_cype_button({info_rc.x + 10, info_rc.bottom() - 34, 215, 24},
                             vg.tipo == model::TipoElementoCimentacion::VigaCentradora
                                 ? "Viga: Centradora (cambiar)"
                                 : "Viga: De Atado (cambiar)",
                             "UNIENC_TOG_VIGA");
            draw_cype_button({info_rc.x + 233, info_rc.bottom() - 34, 215, 24},
                             "+ Nuevo Encepado en Obra", "UNIENC_ADD_ENC");
        }

        draw_cype_button({mx + mw - 196, my + mh - 36, 88, 24}, "Aceptar", "MODAL_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    } else if (ctx->app->active_modal_dialog() == ActiveModalDialog::GeneradorViento3dYOrografia) {
        // DIÁLOGO 50 (Fase 23 / A-065): Asistente Global de Cargas de Viento 3D y Efectos Orográficos (`veviento.dll`, `vientoorog.dll`) — 960 x 640
        const int mw = 960;
        const int mh = 640;
        const int mx = std::max(24, (win_w - mw) / 2);
        const int my = std::max(24, (win_h - mh) / 2);
        RectPx mrc{mx, my, mw, mh};
        FillRectColor(hdc, mrc, {240, 242, 246});
        draw_cype_title_bar(mrc, "Acción Global del Viento 3D, Zonificación A–E / F–J y Efectos Orográficos (veviento.dll / vientoorog.dll)");
        DrawBorderRect(hdc, mrc, {110, 20, 20});

        auto& dlg_w = ctx->app->dlg_generador_viento_3d();
        const auto& cfg_w = dlg_w.config();
        const auto& res_w = dlg_w.resumen_actual();

        // Barra de 3 pestañas interactivas
        draw_cype_button({mx + 14,  my + 34, 300, 26}, "1. Normativa, Viento Básico y Dinámica", "W3D_TAB_0", dlg_w.active_tab_index() == 0);
        draw_cype_button({mx + 320, my + 34, 305, 26}, "2. Efectos Orográficos (+X/+Y/-X/-Y)",    "W3D_TAB_1", dlg_w.active_tab_index() == 1);
        draw_cype_button({mx + 631, my + 34, 315, 26}, "3. Zonificación 3D (A–J) y Plantas",      "W3D_TAB_2", dlg_w.active_tab_index() == 2);

        RectPx grp{mx + 12, my + 66, mw - 24, mh - 114};
        if (dlg_w.active_tab_index() == 0) {
            draw_cype_group_box(grp, "Normativa internacional, velocidad básica, exposición, cerramiento y curva q_p(z)");
            draw_cype_button({grp.x + 14, grp.y + 24, 430, 24},
                             "Norma: " + std::string(codes::WindOrography3dEngine::nombre_norma(cfg_w.norma)),
                             "W3D_CYC_NORMA", true);
            draw_cype_button({grp.x + 454, grp.y + 24, 464, 24},
                             "Aspereza / Exposición: Grado " + std::to_string(static_cast<int>(cfg_w.grado_aspereza) + 1) + " (clic para ciclar)",
                             "W3D_CYC_ASP");

            DrawTextUtf8(hdc, {grp.x + 14, grp.y + 58, 165, 22}, "Velocidad básica vb (m/s):", {20, 24, 32}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
            draw_cype_edit_box({grp.x + 184, grp.y + 58, 86, 22}, GuiEditField::Viento3dVelocidadVb, FormatDoubleCompact(cfg_w.velocidad_basica_vb_m_s, 1), "EDIT_W3D_VB");
            DrawTextUtf8(hdc, {grp.x + 284, grp.y + 58, 165, 22}, "Altura peto cubierta hp (m):", {20, 24, 32}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
            draw_cype_edit_box({grp.x + 454, grp.y + 58, 80, 22}, GuiEditField::Viento3dAlturaPetoHp, FormatDoubleCompact(cfg_w.altura_peto_cubierta_hp_m, 2), "EDIT_W3D_HP");
            draw_cype_checkbox({grp.x + 550, grp.y + 58, 360, 22}, cfg_w.calcular_cscd_dinamico,
                               "Calcular factor dinámico estructural cs·cd / ráfaga G", "W3D_TOG_CSCD");

            draw_cype_button({grp.x + 14, grp.y + 90, 430, 24},
                             "Cerramiento: " + std::string(codes::WindOrography3dEngine::nombre_cerramiento(cfg_w.modo_cerramiento)),
                             "W3D_CYC_CERR");
            draw_cype_button({grp.x + 454, grp.y + 90, 464, 24},
                             "Cubierta: " + std::string(codes::WindOrography3dEngine::nombre_tipologia_cubierta(cfg_w.tipologia_cubierta)),
                             "W3D_CYC_CUB");

            // Gráfica GDI en vivo de q_p(z) para el rumbo activo
            RectPx plot_rc{grp.x + 14, grp.y + 126, grp.width - 28, grp.height - 140};
            FillRectColor(hdc, plot_rc, {255, 255, 255});
            DrawBorderRect(hdc, plot_rc, {148, 163, 184});
            DrawTextUtf8(hdc, {plot_rc.x + 12, plot_rc.y + 8, plot_rc.width - 24, 20},
                         "Perfil vertical de presión dinámica de punta qp(z) — qb = " + FormatDoubleCompact(res_w.presion_basica_qb_kn_m2, 3) +
                         " kN/m² | H = " + FormatDoubleCompact(res_w.altura_coronacion_h_m, 2) +
                         " m | cs·cd = " + FormatDoubleCompact(res_w.factor_cscd_por_rumbo[static_cast<std::size_t>(dlg_w.rumbo_seleccionado())], 3),
                         {15, 23, 42}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);

            const auto& curva = dlg_w.curva_presiones_rumbo_activo();
            if (curva.size() >= 2) {
                double max_qp = 0.5;
                double max_z = 5.0;
                for (const auto& pt : curva) {
                    max_qp = std::max(max_qp, pt.qp_punta_kn_m2 * 1.15);
                    max_z = std::max(max_z, pt.z_m);
                }
                const int gx0 = plot_rc.x + 56;
                const int gy0 = plot_rc.bottom() - 28;
                const int gw = plot_rc.width - 96;
                const int gh = plot_rc.height - 64;

                HPEN pen_curve = CreatePen(PS_SOLID, 2, RGB(2, 132, 199));
                HGDIOBJ old_p = SelectObject(hdc, pen_curve);
                for (std::size_t i = 0; i < curva.size(); ++i) {
                    const int px = gx0 + static_cast<int>((curva[i].qp_punta_kn_m2 / max_qp) * gw);
                    const int py = gy0 - static_cast<int>((curva[i].z_m / max_z) * gh);
                    if (i == 0) MoveToEx(hdc, px, py, nullptr);
                    else LineTo(hdc, px, py);
                }
                SelectObject(hdc, old_p);
                DeleteObject(pen_curve);
            }
        } else if (dlg_w.active_tab_index() == 1) {
            draw_cype_group_box(grp, "Configuración orográfica independiente por rumbo (+X, +Y, -X, -Y) — vientoorog.dll");
            for (int r = 0; r < 4; ++r) {
                const auto rumbo = static_cast<codes::RumboVientoCardinal>(r);
                draw_cype_button({grp.x + 14 + r * 226, grp.y + 22, 218, 24},
                                 std::string(codes::WindOrography3dEngine::nombre_rumbo(rumbo)),
                                 "W3D_SEL_RUMBO_" + std::to_string(r),
                                 dlg_w.rumbo_seleccionado() == rumbo);
            }
            const std::size_t r_idx = static_cast<std::size_t>(dlg_w.rumbo_seleccionado());
            const auto& porog = dlg_w.perfil_orografico_activo();
            draw_cype_checkbox({grp.x + 14, grp.y + 56, 220, 22}, cfg_w.rumbos_activos[r_idx],
                               "Activar generación en este rumbo", "W3D_TOG_RUMBO_ACT");
            draw_cype_button({grp.x + 246, grp.y + 54, 420, 24},
                             "Relieve: " + std::string(codes::WindOrography3dEngine::nombre_orografia(porog.tipo)),
                             "W3D_CYC_OROG", true);
            draw_cype_button({grp.x + 676, grp.y + 54, 242, 24},
                             "Copiar relieve a los 4 rumbos", "W3D_COPY_OROG_ALL");

            DrawTextUtf8(hdc, {grp.x + 14, grp.y + 90, 145, 22}, "Altura cresta H (m):", {20, 24, 32}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
            draw_cype_edit_box({grp.x + 162, grp.y + 90, 74, 22}, GuiEditField::Viento3dOrogAlturaCrestaH, FormatDoubleCompact(porog.altura_cresta_h_m, 1), "EDIT_W3D_OROG_H");
            DrawTextUtf8(hdc, {grp.x + 250, grp.y + 90, 155, 22}, "Long. barlovento Lu (m):", {20, 24, 32}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
            draw_cype_edit_box({grp.x + 408, grp.y + 90, 74, 22}, GuiEditField::Viento3dOrogLongBarloventoLu, FormatDoubleCompact(porog.longitud_barlovento_lu_m, 1), "EDIT_W3D_OROG_LU");
            DrawTextUtf8(hdc, {grp.x + 494, grp.y + 90, 150, 22}, "Long. sotavento Ld (m):", {20, 24, 32}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
            draw_cype_edit_box({grp.x + 646, grp.y + 90, 74, 22}, GuiEditField::Viento3dOrogLongSotaventoLd, FormatDoubleCompact(porog.longitud_sotavento_ld_m, 1), "EDIT_W3D_OROG_LD");
            DrawTextUtf8(hdc, {grp.x + 732, grp.y + 90, 106, 22}, "Posición x (m):", {20, 24, 32}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
            draw_cype_edit_box({grp.x + 840, grp.y + 90, 78, 22}, GuiEditField::Viento3dOrogDistanciaX, FormatDoubleCompact(porog.distancia_edificio_x_m, 1), "EDIT_W3D_OROG_X");

            // Esquema GDI del accidente topográfico + valores c_o(H), K_zt(H), q_p(H)
            RectPx sk_rc{grp.x + 14, grp.y + 124, grp.width - 28, grp.height - 138};
            FillRectColor(hdc, sk_rc, {255, 255, 255});
            DrawBorderRect(hdc, sk_rc, {148, 163, 184});
            const auto orog_top = codes::WindOrography3dEngine::calcular_factor_orografico(
                cfg_w.norma, cfg_w.grado_aspereza, porog, res_w.altura_coronacion_h_m);
            DrawTextUtf8(hdc, {sk_rc.x + 12, sk_rc.y + 8, sk_rc.width - 24, 22},
                         "Resultado en coronación (z = " + FormatDoubleCompact(res_w.altura_coronacion_h_m, 2) +
                         " m): Φ = " + FormatDoubleCompact(orog_top.pendiente_phi, 3) +
                         " | s = " + FormatDoubleCompact(orog_top.factor_ubicacion_s, 3) +
                         " | co(H) = " + FormatDoubleCompact(orog_top.co_velocidad, 3) +
                         " | Kzt(H) = " + FormatDoubleCompact(orog_top.kzt_presion, 3) +
                         " | qp(H) = " + FormatDoubleCompact(res_w.qp_coronacion_por_rumbo_kn_m2[r_idx], 3) + " kN/m²",
                         {22, 101, 52}, DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);

            const int base_y = sk_rc.bottom() - 36;
            const int crest_x = sk_rc.x + sk_rc.width / 2;
            const int crest_h_px = (porog.tipo == codes::TipoOrografiaTerreno::TerrenoLlano) ? 0 : 95;
            HPEN pen_terr = CreatePen(PS_SOLID, 3, RGB(101, 67, 33));
            HGDIOBJ old_p = SelectObject(hdc, pen_terr);
            MoveToEx(hdc, sk_rc.x + 40, base_y, nullptr);
            LineTo(hdc, crest_x - 160, base_y);
            LineTo(hdc, crest_x, base_y - crest_h_px);
            if (porog.tipo == codes::TipoOrografiaTerreno::EscarpaduraAscendente) {
                LineTo(hdc, sk_rc.right() - 40, base_y - crest_h_px);
            } else {
                LineTo(hdc, crest_x + 180, base_y);
                LineTo(hdc, sk_rc.right() - 40, base_y);
            }
            SelectObject(hdc, old_p);
            DeleteObject(pen_terr);
        } else {
            draw_cype_group_box(grp, "Aplicación de cargas superficiales zonificadas 3D (Paños / Láminas) y cargas por planta");
            draw_cype_checkbox({grp.x + 14,  grp.y + 24, 210, 22}, cfg_w.aplicar_sobre_panyos,
                               "Aplicar en Paños (Panyo3d)", "W3D_TOG_PANYOS");
            draw_cype_checkbox({grp.x + 234, grp.y + 24, 230, 22}, cfg_w.aplicar_sobre_laminas,
                               "Aplicar en Láminas (Lamina3d)", "W3D_TOG_LAMINAS");
            draw_cype_checkbox({grp.x + 474, grp.y + 24, 240, 22}, cfg_w.zonificar_bordes_esquinas,
                               "Zonificar bordes A–C y F–J", "W3D_TOG_ZONAS");
            draw_cype_checkbox({grp.x + 722, grp.y + 24, 200, 22}, cfg_w.generar_cargas_en_plantas,
                               "Cargas en Plantas (±e)", "W3D_TOG_PLANTAS");

            RectPx tbl_rc{grp.x + 14, grp.y + 56, grp.width - 28, grp.height - 70};
            FillRectColor(hdc, tbl_rc, {255, 255, 255});
            DrawBorderRect(hdc, tbl_rc, {148, 163, 184});
            DrawTextUtf8(hdc, {tbl_rc.x + 10, tbl_rc.y + 8, tbl_rc.width - 20, tbl_rc.height - 16},
                         dlg_w.generar_listado_justificativo(ctx->app->obra()),
                         {20, 26, 36}, DT_LEFT | DT_TOP | DT_WORDBREAK, ctx->font_mono);
        }

        draw_cype_button({mx + 14, my + mh - 36, 250, 24}, "Ver Memoria Justificativa Completa", "W3D_BTN_REPORT");
        draw_cype_button({mx + mw - 246, my + mh - 36, 138, 24}, "Generar Cargas 3D", "MODAL_OK", true);
        draw_cype_button({mx + mw - 100, my + mh - 36, 88, 24}, "Cancelar", "MODAL_CANCEL");
    }
    if (ctx->app->open_ribbon_submenu().visible && !ctx->app->open_ribbon_submenu().items.empty()) {
        const auto& sm = ctx->app->open_ribbon_submenu();
        const int item_h = 26;
        const int menu_w = 270;
        const int menu_h = static_cast<int>(sm.items.size()) * item_h + 28;
        const int menu_x = std::clamp(sm.anchor_x, 8, std::max(8, win_w - menu_w - 8));
        const int menu_y = std::clamp(sm.anchor_y, 52, std::max(52, win_h - menu_h - 24));
        RectPx menu_rc{menu_x, menu_y, menu_w, menu_h};
        FillRectColor(hdc, menu_rc, {250, 251, 254});
        FillRectColor(hdc, {menu_x, menu_y, menu_w, 22}, {30, 58, 138});
        DrawTextUtf8(hdc, {menu_x + 8, menu_y, menu_w - 16, 22}, sm.parent_title, {255, 255, 255},
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_bold);
        DrawBorderRect(hdc, menu_rc, {36, 114, 200});
        for (std::size_t i = 0; i < sm.items.size(); ++i) {
            RectPx irc{menu_x + 3, menu_y + 24 + static_cast<int>(i) * item_h, menu_w - 6, item_h};
            const bool hov = irc.contains(ctx->hover_mouse_x, ctx->hover_mouse_y);
            if (hov) {
                FillRectColor(hdc, irc, {36, 114, 200});
            }
            DrawTextUtf8(hdc, {irc.x + 10, irc.y, irc.width - 16, irc.height},
                         sm.items[i].label,
                         hov ? RgbColor{255, 255, 255} : RgbColor{20, 24, 32},
                         DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
            ctx->hit_regions.push_back({irc, "RIBBON_SUBITEM_" + std::to_string(i), sm.items[i].label});
        }
    }

    // 8.8 Fase 15 (A-041): Menú Contextual Emergente del Lienzo 3D (`context_menu_3d`)
    if (ctx->app->context_menu_3d().visible && !ctx->app->context_menu_3d().items.empty()) {
        const auto& cm = ctx->app->context_menu_3d();
        const int item_h = 26;
        const int menu_w = 330;
        const int menu_h = static_cast<int>(cm.items.size()) * item_h + 6;
        const int menu_x = std::clamp(lay.cype_area_dibujo.x + cm.screen_x, 20, std::max(20, win_w - menu_w - 10));
        const int menu_y = std::clamp(lay.cype_area_dibujo.y + cm.screen_y, 30, std::max(30, win_h - menu_h - 30));
        RectPx menu_rc{menu_x, menu_y, menu_w, menu_h};
        FillRectColor(hdc, menu_rc, {250, 250, 252});
        DrawBorderRect(hdc, menu_rc, {36, 114, 200});
        for (std::size_t i = 0; i < cm.items.size(); ++i) {
            RectPx irc{menu_x + 3, menu_y + 3 + static_cast<int>(i) * item_h, menu_w - 6, item_h};
            const bool hov = irc.contains(ctx->hover_mouse_x, ctx->hover_mouse_y);
            if (hov) {
                FillRectColor(hdc, irc, {36, 114, 200});
            }
            DrawTextUtf8(hdc, {irc.x + 10, irc.y, irc.width - 16, irc.height},
                         cm.items[i].label,
                         hov ? RgbColor{255, 255, 255} : RgbColor{20, 24, 32},
                         DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
            ctx->hit_regions.push_back({irc, "CTX3D_ITEM_" + std::to_string(i), cm.items[i].label});
        }
    }

    // 8.9 Si hay un desplegable (ComboBox) abierto, dibujarlo encima de cualquier control modal
    if (ctx->open_dropdown != GuiDropdownId::None) {
        std::vector<std::string> items;
        auto& dlg = ctx->app->dlg_datos_generales();
        switch (ctx->open_dropdown) {
            case GuiDropdownId::AceroLaminado:
                items = dlg.catalogo_aceros_laminados();
                break;
            case GuiDropdownId::AceroConformado:
                items = dlg.catalogo_aceros_conformados();
                break;
            case GuiDropdownId::HormigonPerfil:
            case GuiDropdownId::HormigonPilares:
            case GuiDropdownId::HormigonVigas:
            case GuiDropdownId::HormigonCimentacion:
                items = dlg.catalogo_hormigones();
                break;
            case GuiDropdownId::AceroBarras:
                items = dlg.catalogo_aceros_barras();
                break;
            case GuiDropdownId::AridoHormigon:
                items = dlg.catalogo_aridos();
                break;
            case GuiDropdownId::AmbienteVigas:
                items = dlg.catalogo_ambientes();
                break;
            case GuiDropdownId::NormaHormigon:
                for (const auto& n : codes::NormativaEngine::catalogo_normas(codes::FamiliaNormativa::Hormigon)) items.push_back(n.nombre_visible);
                break;
            case GuiDropdownId::NormaAceroLaminado:
                for (const auto& n : codes::NormativaEngine::catalogo_normas(codes::FamiliaNormativa::AceroLaminado)) items.push_back(n.nombre_visible);
                break;
            case GuiDropdownId::NormaAceroConformado:
                for (const auto& n : codes::NormativaEngine::catalogo_normas(codes::FamiliaNormativa::AceroConformado)) items.push_back(n.nombre_visible);
                break;
            case GuiDropdownId::NormaMadera:
                for (const auto& n : codes::NormativaEngine::catalogo_normas(codes::FamiliaNormativa::Madera)) items.push_back(n.nombre_visible);
                break;
            case GuiDropdownId::NormaAluminio:
                for (const auto& n : codes::NormativaEngine::catalogo_normas(codes::FamiliaNormativa::Aluminio)) items.push_back(n.nombre_visible);
                break;
            case GuiDropdownId::NormaSismo:
                items = {"NCSE-02", "Eurocódigo 8 (EN 1998-1)", "ASCE 7-22", "CFE Sismo (México)"};
                break;
            case GuiDropdownId::MaderaClase:
                items = dlg.catalogo_maderas();
                break;
            case GuiDropdownId::MaderaServicio:
                items = dlg.catalogo_clases_servicio_madera();
                break;
            case GuiDropdownId::AluminioAleacion:
                items = dlg.catalogo_aluminios();
                break;
            case GuiDropdownId::FuegoResistenciaMin:
                items = {"R 15", "R 30", "R 45", "R 60", "R 90", "R 120", "R 180", "R 240"};
                break;
            case GuiDropdownId::EstadosLimiteNieve:
                items = {"Altitud <= 1000 m", "Altitud > 1000 m", "Sin sobrecarga de nieve"};
                break;
            case GuiDropdownId::BarraDescSerie:
                items = ctx->app->dlg_describir_barra().list_available_series(ctx->app->obra());
                break;
            case GuiDropdownId::BarraDescPerfil:
                items = ctx->app->dlg_describir_barra().list_available_profiles(ctx->app->obra());
                break;
            case GuiDropdownId::BarraDescMaterial:
                items = ctx->app->dlg_describir_barra().list_available_materials();
                break;
            case GuiDropdownId::BarraDescDisposicionCompuesta:
                for (int d = 0; d <= 8; ++d) {
                    items.push_back(std::string(DialogoDescribirPerfilBarra::nombre_disposicion_compuesta(
                        static_cast<model::DisposicionCompuestaPerfil>(d))));
                }
                break;
            case GuiDropdownId::CargaNudoHipotesis:
            case GuiDropdownId::CargaBarraHipotesis:
            case GuiDropdownId::CargaPanyoHipotesis:
            case GuiDropdownId::CargaLaminaHipotesis:
                items = DialogoCargaNudo::list_hipotesis_labels(ctx->app->obra());
                break;
            case GuiDropdownId::CargaBarraTipo:
                for (int t = 0; t <= 6; ++t) {
                    items.push_back(std::string(DialogoCargaBarra::nombre_tipo(
                        static_cast<model::TipoCargaBarra>(t))));
                }
                break;
            case GuiDropdownId::CargaPanyoAmbito:
                for (int a = 0; a <= 5; ++a) {
                    items.push_back(std::string(DialogoCargaSuperficialPanyo::nombre_ambito(
                        static_cast<model::AmbitoCargaSuperficial>(a))));
                }
                break;
            case GuiDropdownId::CargaPanyoModoLey:
                for (int m = 0; m <= 3; ++m) {
                    items.push_back(std::string(DialogoCargaSuperficialPanyo::nombre_modo_ley_variable(
                        static_cast<model::ModoLeyVariableCargaSuperficial>(m))));
                }
                break;
            case GuiDropdownId::CargaLaminaTipo:
                for (int t = 0; t <= 4; ++t) {
                    items.push_back(std::string(DialogoCargaLamina::nombre_tipo(
                        static_cast<model::TipoCargaLamina>(t))));
                }
                break;
            case GuiDropdownId::GenPortTipologiaVano:
                items = {"Pórtico a dos aguas", "Pórtico a un agua", "Cercha / Celosía"};
                break;
            case GuiDropdownId::GenPortSerieCorreas:
                items = {"ZF", "CF", "IPE"};
                break;
            case GuiDropdownId::GenPortAceroCorreas:
                items = {"S235", "S275", "S355"};
                break;
            case GuiDropdownId::GenPortFijacionCorreas:
                items = {"Cubierta rígida", "Fijación por gancho", "Sin fijación"};
                break;
            case GuiDropdownId::GenPortZonaNieve:
                items = {"Zona 1", "Zona 2", "Zona 3", "Zona 4", "Zona 5", "Zona 6"};
                break;
            case GuiDropdownId::GenPortZonaViento:
                items = {
                    "Zona A (26 m/s - 0.42 kN/m²)",
                    "Zona B (27 m/s - 0.45 kN/m²)",
                    "Zona C (29 m/s - 0.52 kN/m²)"
                };
                break;
            case GuiDropdownId::GenPortAsperezaViento:
                items = {
                    "Grado I (Borde del mar)",
                    "Grado II (Rural llano)",
                    "Grado III (Rural accidentado)",
                    "Grado IV (Urbana / Industrial)"
                };
                break;
            case GuiDropdownId::Res3dMagnitudLamina:
                items = {
                    "Tensión de Von Mises Máx (MPa)",
                    "Desplazamiento Total |U| (mm)",
                    "Esfuerzo Axil Unitario Nx (kN/m)",
                    "Momento Flector Unitario Mx (kN·m/m)",
                    "Cuantía Wood-Armer Cara Inf X (cm²/m)",
                    "Cuantía Wood-Armer Cara Sup X (cm²/m)"
                };
                break;
            case GuiDropdownId::ExportFormatoFichero:
                for (int f = 0; f <= 14; ++f) {
                    items.push_back(std::string(DialogoExportacionFichero::nombre_formato(
                        static_cast<FormatoExportacionUnificado>(f))));
                }
                break;
            case GuiDropdownId::UnionDiametroTornillo:
                items = DialogoEditorUnionMetalica::diametros_tornillos_disponibles();
                break;
            case GuiDropdownId::FuegoClaseResistencia:
                items = DialogoResistenciaFuego::clases_resistencia_disponibles();
                break;
            case GuiDropdownId::FuegoTipoRevestimiento:
                items = DialogoResistenciaFuego::revestimientos_disponibles();
                break;
            default:
                break;
        }
        if (!items.empty()) {
            const int item_h = 22;
            const int pop_w = std::max(180, ctx->dropdown_anchor_rc.width);
            const int pop_h = static_cast<int>(items.size()) * item_h + 4;
            const int pop_x = ctx->dropdown_anchor_rc.x;
            const int pop_y = std::min(win_h - pop_h - 10, ctx->dropdown_anchor_rc.bottom());
            RectPx pop_rc{pop_x, pop_y, pop_w, pop_h};
            FillRectColor(hdc, pop_rc, {255, 255, 255});
            DrawBorderRect(hdc, pop_rc, {0, 102, 204});
            for (std::size_t i = 0; i < items.size(); ++i) {
                RectPx irc{pop_x + 2, pop_y + 2 + static_cast<int>(i) * item_h, pop_w - 4, item_h};
                const bool ihov = irc.contains(ctx->hover_mouse_x, ctx->hover_mouse_y);
                if (ihov) {
                    FillRectColor(hdc, irc, {0, 120, 215});
                }
                DrawTextUtf8(hdc, {irc.x + 6, irc.y, irc.width - 12, irc.height}, items[i],
                             ihov ? RgbColor{255, 255, 255} : RgbColor{20, 22, 26},
                             DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_ui);
                ctx->hit_regions.push_back({irc, "DD_PICK_" + std::to_string(i), items[i]});
            }
        }
    }

    // 9. Selector inferior de solapas (Estructura / Cimentación) y Barra de Estado
    FillRectColor(hdc, {0, lay.franja_selector_solapas.y, win_w, 20}, pal.solapa_inferior_inactiva);
    const bool is_est = (ctx->app->active_solapa() == model::SolapaActiva::Estructura);
    FillRectColor(hdc, lay.tab_solapa_estructura, is_est ? pal.solapa_inferior_activa : pal.solapa_inferior_inactiva);
    DrawBorderRect(hdc, lay.tab_solapa_estructura, pal.panel_borde_control);
    DrawTextUtf8(hdc, lay.tab_solapa_estructura, "Estructura", pal.panel_texto_primario,
                 DT_CENTER | DT_VCENTER | DT_SINGLELINE, is_est ? ctx->font_bold : ctx->font_ui);

    FillRectColor(hdc, lay.tab_solapa_cimentacion, !is_est ? pal.solapa_inferior_activa : pal.solapa_inferior_inactiva);
    DrawBorderRect(hdc, lay.tab_solapa_cimentacion, pal.panel_borde_control);
    DrawTextUtf8(hdc, lay.tab_solapa_cimentacion, "Cimentación", pal.panel_texto_primario,
                 DT_CENTER | DT_VCENTER | DT_SINGLELINE, !is_est ? ctx->font_bold : ctx->font_ui);

    FillRectColor(hdc, {0, lay.barra_estado.y, win_w, lay.barra_estado.height}, pal.barra_estado_fondo);
    DrawTextUtf8(hdc, {8, lay.barra_estado.y, win_w - 16, lay.barra_estado.height},
                 ctx->app->status_bar_text(), pal.panel_texto_primario,
                 DT_LEFT | DT_VCENTER | DT_SINGLELINE, ctx->font_small);
}

void CommitActiveEditField(Win32GuiContext* ctx) {
    if (!ctx || !ctx->app || ctx->active_edit_field == GuiEditField::None) return;
    auto& app = *ctx->app;
    auto& dg = app.dlg_datos_generales().draft_mut();
    const std::string val = ctx->edit_buffer;

    auto parse_pos_double = [](const std::string& s, double fallback) -> double {
        try {
            std::string clean = s;
            for (char& c : clean) {
                if (c == ',') c = '.';
            }
            const double v = std::stod(clean);
            return v >= 0.0 ? v : fallback;
        } catch (...) {
            return fallback;
        }
    };

    switch (ctx->active_edit_field) {
        case GuiEditField::NuevaObraDirectorio:
            if (!val.empty()) app.dlg_nueva_obra().set_directorio(val);
            break;
        case GuiEditField::NuevaObraClave:
            if (!val.empty()) app.dlg_nueva_obra().set_nombre_fichero(val);
            break;
        case GuiEditField::NuevaObraDescripcion:
            app.dlg_nueva_obra().set_descripcion(val);
            break;
        case GuiEditField::DatosGenDescrObra:
            dg.descripcion = val;
            break;
        case GuiEditField::TerrenoPersistenteMpa:
            dg.tension_terreno_persistente_mpa = parse_pos_double(val, dg.tension_terreno_persistente_mpa);
            break;
        case GuiEditField::TerrenoAccidentalMpa:
            dg.tension_terreno_accidental_mpa = parse_pos_double(val, dg.tension_terreno_accidental_mpa);
            break;
        case GuiEditField::PiloteRozamientoFusteKpa:
            dg.pilotes_hormigon.excentricidad_momento_minimo_m = parse_pos_double(val, dg.pilotes_hormigon.excentricidad_momento_minimo_m);
            break;
        case GuiEditField::PiloteFraccionDiametro:
            dg.pilotes_hormigon.factor_pilotes_punta = parse_pos_double(val, dg.pilotes_hormigon.factor_pilotes_punta);
            break;
        case GuiEditField::PiloteLongNoColabSupM:
            dg.pilotes_hormigon.coeficiente_pandeo = parse_pos_double(val, dg.pilotes_hormigon.coeficiente_pandeo);
            break;
        case GuiEditField::MicropiloteAdherenciaKpa:
            dg.micropilotes.excentricidad_momento_minimo_m = parse_pos_double(val, dg.micropilotes.excentricidad_momento_minimo_m);
            break;
        case GuiEditField::MicropiloteLongNoColabM:
            dg.micropilotes.coeficiente_pandeo = parse_pos_double(val, dg.micropilotes.coeficiente_pandeo);
            break;
        case GuiEditField::HormigonRecubrimientoCm:
            dg.recubrimiento_geometrico_cm = parse_pos_double(val, dg.recubrimiento_geometrico_cm);
            break;
        case GuiEditField::HormigonMermaPct:
            dg.merma_acero_pct = parse_pos_double(val, dg.merma_acero_pct);
            break;
        case GuiEditField::SismoAceleracionG: {
            const double v = parse_pos_double(val, dg.aceleracion_sismica_basica_g);
            dg.aceleracion_sismica_basica_g = v;
            app.dlg_datos_generales().config_sismo_mut().aceleracion_basica_ag_g = v;
            break;
        }
        case GuiEditField::SismoFactorSueloS: {
            const double v = parse_pos_double(val, app.dlg_datos_generales().config_sismo().coeficiente_contribucion_k);
            app.dlg_datos_generales().config_sismo_mut().coeficiente_contribucion_k = v;
            break;
        }
        case GuiEditField::SismoAmortiguamientoPct:
            app.dlg_datos_generales().config_sismo_mut().amortiguamiento_porcentaje =
                parse_pos_double(val, app.dlg_datos_generales().config_sismo().amortiguamiento_porcentaje);
            break;
        case GuiEditField::SismoFactorQ: {
            const double v = parse_pos_double(val, app.dlg_datos_generales().config_sismo().factor_comportamiento_qx);
            dg.factor_ductilidad_q = v;
            app.dlg_datos_generales().config_sismo_mut().factor_comportamiento_qx = v;
            app.dlg_datos_generales().config_sismo_mut().factor_comportamiento_qy = v;
            break;
        }
        case GuiEditField::FuegoTempCriticaC:
            app.dlg_datos_generales().config_fuego_mut().temperatura_critica_acero_c =
                parse_pos_double(val, app.dlg_datos_generales().config_fuego().temperatura_critica_acero_c);
            break;
        case GuiEditField::CadCotaTrabajoZ: {
            try {
                std::string clean = val;
                for (char& c : clean) if (c == ',') c = '.';
                app.set_cota_trabajo_actual_m(std::stod(clean));
            } catch (...) {}
            break;
        }
        case GuiEditField::CadQuickCoordExpr:
            if (!val.empty()) {
                app.drawing_state().coord_quick_expression = val;
            }
            break;
        case GuiEditField::CadModalCoordX: {
            try {
                std::string clean = val;
                for (char& c : clean) if (c == ',') c = '.';
                app.drawing_state().coord_input_x_m = std::stod(clean);
            } catch (...) {}
            break;
        }
        case GuiEditField::CadModalCoordY: {
            try {
                std::string clean = val;
                for (char& c : clean) if (c == ',') c = '.';
                app.drawing_state().coord_input_y_m = std::stod(clean);
            } catch (...) {}
            break;
        }
        case GuiEditField::CadModalCoordZ: {
            try {
                std::string clean = val;
                for (char& c : clean) if (c == ',') c = '.';
                app.drawing_state().coord_input_z_m = std::stod(clean);
            } catch (...) {}
            break;
        }
        // Fase 14 (A-036): Campos numéricos de diálogos de Nudos y Barras
        case GuiEditField::NudoVincExtKx:
            app.dlg_vinc_ext_nudo().datos_mut().kx_kn_m = parse_pos_double(val, app.dlg_vinc_ext_nudo().datos().kx_kn_m);
            break;
        case GuiEditField::NudoVincExtKy:
            app.dlg_vinc_ext_nudo().datos_mut().ky_kn_m = parse_pos_double(val, app.dlg_vinc_ext_nudo().datos().ky_kn_m);
            break;
        case GuiEditField::NudoVincExtKz:
            app.dlg_vinc_ext_nudo().datos_mut().kz_kn_m = parse_pos_double(val, app.dlg_vinc_ext_nudo().datos().kz_kn_m);
            break;
        case GuiEditField::NudoVincExtKtx:
            app.dlg_vinc_ext_nudo().datos_mut().ktx_knm_rad = parse_pos_double(val, app.dlg_vinc_ext_nudo().datos().ktx_knm_rad);
            break;
        case GuiEditField::NudoVincExtKty:
            app.dlg_vinc_ext_nudo().datos_mut().kty_knm_rad = parse_pos_double(val, app.dlg_vinc_ext_nudo().datos().kty_knm_rad);
            break;
        case GuiEditField::NudoVincExtKtz:
            app.dlg_vinc_ext_nudo().datos_mut().ktz_knm_rad = parse_pos_double(val, app.dlg_vinc_ext_nudo().datos().ktz_knm_rad);
            break;
        case GuiEditField::NudoVincExtVecX:
            try { app.dlg_vinc_ext_nudo().datos_mut().vector_direccion_o_normal.x = std::stod(val); } catch (...) {}
            break;
        case GuiEditField::NudoVincExtVecY:
            try { app.dlg_vinc_ext_nudo().datos_mut().vector_direccion_o_normal.y = std::stod(val); } catch (...) {}
            break;
        case GuiEditField::NudoVincExtVecZ:
            try { app.dlg_vinc_ext_nudo().datos_mut().vector_direccion_o_normal.z = std::stod(val); } catch (...) {}
            break;
        case GuiEditField::NudoVincExtDespX:
            try { app.dlg_vinc_ext_nudo().datos_mut().desp_prescrito_m.x = std::stod(val); } catch (...) {}
            break;
        case GuiEditField::NudoVincExtDespY:
            try { app.dlg_vinc_ext_nudo().datos_mut().desp_prescrito_m.y = std::stod(val); } catch (...) {}
            break;
        case GuiEditField::NudoVincExtDespZ:
            try { app.dlg_vinc_ext_nudo().datos_mut().desp_prescrito_m.z = std::stod(val); } catch (...) {}
            break;
        case GuiEditField::NudoVincIntAlpha:
            app.dlg_vinc_int_nudo().set_grado_empotramiento(parse_pos_double(val, app.dlg_vinc_int_nudo().grado_empotramiento()));
            break;
        case GuiEditField::NudoVincIntRadio:
            app.dlg_vinc_int_nudo().set_radio_dimension_finita_m(parse_pos_double(val, app.dlg_vinc_int_nudo().radio_dimension_finita_m()));
            break;
        case GuiEditField::BarraDescSepPerfilesMm:
            app.dlg_describir_barra().set_separacion_perfiles_mm(parse_pos_double(val, app.dlg_describir_barra().separacion_perfiles_mm()));
            break;
        case GuiEditField::BarraDescSepPresillasM:
            app.dlg_describir_barra().set_separacion_presillas_m(parse_pos_double(val, app.dlg_describir_barra().separacion_presillas_m()));
            break;
        case GuiEditField::BarraDescCartelaLongIniM:
            app.dlg_describir_barra().cartelas_mut().longitud_ini_m = parse_pos_double(val, app.dlg_describir_barra().cartelas().longitud_ini_m);
            break;
        case GuiEditField::BarraDescCartelaCantoIniMm:
            app.dlg_describir_barra().cartelas_mut().canto_adicional_ini_mm = parse_pos_double(val, app.dlg_describir_barra().cartelas().canto_adicional_ini_mm);
            break;
        case GuiEditField::BarraDescCartelaLongFinM:
            app.dlg_describir_barra().cartelas_mut().longitud_fin_m = parse_pos_double(val, app.dlg_describir_barra().cartelas().longitud_fin_m);
            break;
        case GuiEditField::BarraDescCartelaCantoFinMm:
            app.dlg_describir_barra().cartelas_mut().canto_adicional_fin_mm = parse_pos_double(val, app.dlg_describir_barra().cartelas().canto_adicional_fin_mm);
            break;
        case GuiEditField::BarraDispAnguloDeg:
            try { app.dlg_disposicion_barra().set_angulo_giro_deg(std::stod(val)); } catch (...) {}
            break;
        case GuiEditField::BarraDispDespYIniM:
            try { app.dlg_disposicion_barra().disposicion_mut().desp_y_ini_m = std::stod(val); } catch (...) {}
            break;
        case GuiEditField::BarraDispDespZIniM:
            try { app.dlg_disposicion_barra().disposicion_mut().desp_z_ini_m = std::stod(val); } catch (...) {}
            break;
        case GuiEditField::BarraDispDespYFinM:
            try { app.dlg_disposicion_barra().disposicion_mut().desp_y_fin_m = std::stod(val); } catch (...) {}
            break;
        case GuiEditField::BarraDispDespZFinM:
            try { app.dlg_disposicion_barra().disposicion_mut().desp_z_fin_m = std::stod(val); } catch (...) {}
            break;
        case GuiEditField::BarraPandeoBetaXY:
            app.dlg_pandeo_barra().datos_mut().beta_xy = parse_pos_double(val, app.dlg_pandeo_barra().datos().beta_xy);
            app.dlg_pandeo_barra().datos_mut().modo_xy = model::ModoCalculoPandeo::CoeficienteBetaUsuario;
            break;
        case GuiEditField::BarraPandeoBetaXZ:
            app.dlg_pandeo_barra().datos_mut().beta_xz = parse_pos_double(val, app.dlg_pandeo_barra().datos().beta_xz);
            app.dlg_pandeo_barra().datos_mut().modo_xz = model::ModoCalculoPandeo::CoeficienteBetaUsuario;
            break;
        case GuiEditField::BarraPandeoLkXY:
            app.dlg_pandeo_barra().datos_mut().lk_xy_m = parse_pos_double(val, app.dlg_pandeo_barra().datos().lk_xy_m);
            app.dlg_pandeo_barra().datos_mut().modo_xy = model::ModoCalculoPandeo::LongitudEfectivaLkUsuario;
            break;
        case GuiEditField::BarraPandeoLkXZ:
            app.dlg_pandeo_barra().datos_mut().lk_xz_m = parse_pos_double(val, app.dlg_pandeo_barra().datos().lk_xz_m);
            app.dlg_pandeo_barra().datos_mut().modo_xz = model::ModoCalculoPandeo::LongitudEfectivaLkUsuario;
            break;
        case GuiEditField::BarraPandeoBetaTorsion:
            app.dlg_pandeo_barra().datos_mut().beta_torsion = parse_pos_double(val, app.dlg_pandeo_barra().datos().beta_torsion);
            break;
        case GuiEditField::BarraPanLatBetaSup:
            app.dlg_pandeo_lateral_barra().datos_mut().beta_lt_ala_sup = parse_pos_double(val, app.dlg_pandeo_lateral_barra().datos().beta_lt_ala_sup);
            break;
        case GuiEditField::BarraPanLatBetaInf:
            app.dlg_pandeo_lateral_barra().datos_mut().beta_lt_ala_inf = parse_pos_double(val, app.dlg_pandeo_lateral_barra().datos().beta_lt_ala_inf);
            break;
        case GuiEditField::BarraPanLatLcSup:
            app.dlg_pandeo_lateral_barra().datos_mut().lc_ala_sup_m = parse_pos_double(val, app.dlg_pandeo_lateral_barra().datos().lc_ala_sup_m);
            break;
        case GuiEditField::BarraPanLatLcInf:
            app.dlg_pandeo_lateral_barra().datos_mut().lc_ala_inf_m = parse_pos_double(val, app.dlg_pandeo_lateral_barra().datos().lc_ala_inf_m);
            break;
        case GuiEditField::BarraPanLatC1:
            app.dlg_pandeo_lateral_barra().datos_mut().coeficiente_c1 = parse_pos_double(val, app.dlg_pandeo_lateral_barra().datos().coeficiente_c1);
            break;
        case GuiEditField::BarraFlechaInstLN:
            app.dlg_flecha_barra().datos_mut().flecha_instantanea_sobrecarga.divisor_relativo_l_n =
                std::max(1.0, parse_pos_double(val, app.dlg_flecha_barra().datos().flecha_instantanea_sobrecarga.divisor_relativo_l_n));
            break;
        case GuiEditField::BarraFlechaInstAbsMm:
            app.dlg_flecha_barra().datos_mut().flecha_instantanea_sobrecarga.limite_absoluto_mm =
                parse_pos_double(val, app.dlg_flecha_barra().datos().flecha_instantanea_sobrecarga.limite_absoluto_mm);
            break;
        case GuiEditField::BarraFlechaActivaLN:
            app.dlg_flecha_barra().datos_mut().flecha_activa.divisor_relativo_l_n =
                std::max(1.0, parse_pos_double(val, app.dlg_flecha_barra().datos().flecha_activa.divisor_relativo_l_n));
            break;
        case GuiEditField::BarraFlechaActivaAbsMm:
            app.dlg_flecha_barra().datos_mut().flecha_activa.limite_absoluto_mm =
                parse_pos_double(val, app.dlg_flecha_barra().datos().flecha_activa.limite_absoluto_mm);
            break;
        case GuiEditField::BarraFlechaTotalLN:
            app.dlg_flecha_barra().datos_mut().flecha_total_plazo_infinito.divisor_relativo_l_n =
                std::max(1.0, parse_pos_double(val, app.dlg_flecha_barra().datos().flecha_total_plazo_infinito.divisor_relativo_l_n));
            break;
        case GuiEditField::BarraFlechaTotalAbsMm:
            app.dlg_flecha_barra().datos_mut().flecha_total_plazo_infinito.limite_absoluto_mm =
                parse_pos_double(val, app.dlg_flecha_barra().datos().flecha_total_plazo_infinito.limite_absoluto_mm);
            break;
        case GuiEditField::BarraEmpXYIni:
            app.dlg_empotramiento_barra().datos_mut().emp_xy_ini = std::clamp(parse_pos_double(val, app.dlg_empotramiento_barra().datos().emp_xy_ini), 0.0, 1.0);
            break;
        case GuiEditField::BarraEmpXYFin:
            app.dlg_empotramiento_barra().datos_mut().emp_xy_fin = std::clamp(parse_pos_double(val, app.dlg_empotramiento_barra().datos().emp_xy_fin), 0.0, 1.0);
            break;
        case GuiEditField::BarraEmpXZIni:
            app.dlg_empotramiento_barra().datos_mut().emp_xz_ini = std::clamp(parse_pos_double(val, app.dlg_empotramiento_barra().datos().emp_xz_ini), 0.0, 1.0);
            break;
        case GuiEditField::BarraEmpXZFin:
            app.dlg_empotramiento_barra().datos_mut().emp_xz_fin = std::clamp(parse_pos_double(val, app.dlg_empotramiento_barra().datos().emp_xz_fin), 0.0, 1.0);
            break;
        case GuiEditField::BarraEmpTorsionIni:
            app.dlg_empotramiento_barra().datos_mut().emp_torsion_ini = std::clamp(parse_pos_double(val, app.dlg_empotramiento_barra().datos().emp_torsion_ini), 0.0, 1.0);
            break;
        case GuiEditField::BarraEmpTorsionFin:
            app.dlg_empotramiento_barra().datos_mut().emp_torsion_fin = std::clamp(parse_pos_double(val, app.dlg_empotramiento_barra().datos().emp_torsion_fin), 0.0, 1.0);
            break;
        case GuiEditField::BarraKrotXYIni:
            app.dlg_empotramiento_barra().datos_mut().k_rot_xy_ini_knm_rad = parse_pos_double(val, app.dlg_empotramiento_barra().datos().k_rot_xy_ini_knm_rad);
            break;
        case GuiEditField::BarraKrotXZIni:
            app.dlg_empotramiento_barra().datos_mut().k_rot_xz_ini_knm_rad = parse_pos_double(val, app.dlg_empotramiento_barra().datos().k_rot_xz_ini_knm_rad);
            break;
        case GuiEditField::BarraKrotXYFin:
            app.dlg_empotramiento_barra().datos_mut().k_rot_xy_fin_knm_rad = parse_pos_double(val, app.dlg_empotramiento_barra().datos().k_rot_xy_fin_knm_rad);
            break;
        case GuiEditField::BarraKrotXZFin:
            app.dlg_empotramiento_barra().datos_mut().k_rot_xz_fin_knm_rad = parse_pos_double(val, app.dlg_empotramiento_barra().datos().k_rot_xz_fin_knm_rad);
            break;
        // Fase 14 (A-037): Campos numéricos de diálogos modales de Cargas
        case GuiEditField::CargaNudoFx:
            try { app.dlg_carga_nudo().carga_mut().fuerzas_kn.x = std::stod(val); } catch (...) {}
            break;
        case GuiEditField::CargaNudoFy:
            try { app.dlg_carga_nudo().carga_mut().fuerzas_kn.y = std::stod(val); } catch (...) {}
            break;
        case GuiEditField::CargaNudoFz:
            try { app.dlg_carga_nudo().carga_mut().fuerzas_kn.z = std::stod(val); } catch (...) {}
            break;
        case GuiEditField::CargaNudoMx:
            try { app.dlg_carga_nudo().carga_mut().momentos_knm.x = std::stod(val); } catch (...) {}
            break;
        case GuiEditField::CargaNudoMy:
            try { app.dlg_carga_nudo().carga_mut().momentos_knm.y = std::stod(val); } catch (...) {}
            break;
        case GuiEditField::CargaNudoMz:
            try { app.dlg_carga_nudo().carga_mut().momentos_knm.z = std::stod(val); } catch (...) {}
            break;
        case GuiEditField::CargaNudoDespX:
            try { app.dlg_carga_nudo().carga_mut().desp_prescrito_m.x = std::stod(val); app.dlg_carga_nudo().set_tiene_desplazamiento_prescrito(true); } catch (...) {}
            break;
        case GuiEditField::CargaNudoDespY:
            try { app.dlg_carga_nudo().carga_mut().desp_prescrito_m.y = std::stod(val); app.dlg_carga_nudo().set_tiene_desplazamiento_prescrito(true); } catch (...) {}
            break;
        case GuiEditField::CargaNudoDespZ:
            try { app.dlg_carga_nudo().carga_mut().desp_prescrito_m.z = std::stod(val); app.dlg_carga_nudo().set_tiene_desplazamiento_prescrito(true); } catch (...) {}
            break;
        case GuiEditField::CargaNudoGiroX:
            try { app.dlg_carga_nudo().carga_mut().giro_prescrito_rad.x = std::stod(val); app.dlg_carga_nudo().set_tiene_desplazamiento_prescrito(true); } catch (...) {}
            break;
        case GuiEditField::CargaNudoGiroY:
            try { app.dlg_carga_nudo().carga_mut().giro_prescrito_rad.y = std::stod(val); app.dlg_carga_nudo().set_tiene_desplazamiento_prescrito(true); } catch (...) {}
            break;
        case GuiEditField::CargaNudoGiroZ:
            try { app.dlg_carga_nudo().carga_mut().giro_prescrito_rad.z = std::stod(val); app.dlg_carga_nudo().set_tiene_desplazamiento_prescrito(true); } catch (...) {}
            break;
        case GuiEditField::CargaBarraQIni:
            try { app.dlg_carga_barra().set_q_ini_kn_m(std::stod(val)); } catch (...) {}
            break;
        case GuiEditField::CargaBarraQFin:
            try { app.dlg_carga_barra().set_q_fin_kn_m(std::stod(val)); } catch (...) {}
            break;
        case GuiEditField::CargaBarraXIni:
            try { app.dlg_carga_barra().set_x_ini_rel(std::stod(val)); } catch (...) {}
            break;
        case GuiEditField::CargaBarraXFin:
            try { app.dlg_carga_barra().set_x_fin_rel(std::stod(val)); } catch (...) {}
            break;
        case GuiEditField::CargaBarraDirX:
            try { app.dlg_carga_barra().carga_mut().direccion.x = std::stod(val); } catch (...) {}
            break;
        case GuiEditField::CargaBarraDirY:
            try { app.dlg_carga_barra().carga_mut().direccion.y = std::stod(val); } catch (...) {}
            break;
        case GuiEditField::CargaBarraDirZ:
            try { app.dlg_carga_barra().carga_mut().direccion.z = std::stod(val); } catch (...) {}
            break;
        case GuiEditField::CargaBarraDTUnif:
            try { app.dlg_carga_barra().set_delta_temp_uniforme_c(std::stod(val)); } catch (...) {}
            break;
        case GuiEditField::CargaBarraDTGrad:
            try { app.dlg_carga_barra().set_delta_temp_gradiente_c(std::stod(val)); } catch (...) {}
            break;
        case GuiEditField::CargaBarraPretNp:
            try { app.dlg_carga_barra().set_axil_pretensado_kn(std::stod(val)); } catch (...) {}
            break;
        case GuiEditField::CargaBarraPretEp:
            try { app.dlg_carga_barra().set_excentricidad_pretensado_m(std::stod(val)); } catch (...) {}
            break;
        case GuiEditField::CargaPanyoValorQ:
            try { app.dlg_carga_superficial_panyo().set_valor_kn_m2(std::stod(val)); } catch (...) {}
            break;
        case GuiEditField::CargaPanyoValorQ2:
            try { app.dlg_carga_superficial_panyo().set_valor_q2_kn_m2(std::stod(val)); } catch (...) {}
            break;
        case GuiEditField::CargaPanyoValorQ3:
            try { app.dlg_carga_superficial_panyo().set_valor_q3_kn_m2(std::stod(val)); } catch (...) {}
            break;
        case GuiEditField::CargaPanyoDirX:
            try { app.dlg_carga_superficial_panyo().carga_mut().direccion.x = std::stod(val); } catch (...) {}
            break;
        case GuiEditField::CargaPanyoDirY:
            try { app.dlg_carga_superficial_panyo().carga_mut().direccion.y = std::stod(val); } catch (...) {}
            break;
        case GuiEditField::CargaPanyoDirZ:
            try { app.dlg_carga_superficial_panyo().carga_mut().direccion.z = std::stod(val); } catch (...) {}
            break;
        case GuiEditField::CargaPanyoReferencia:
            if (!val.empty()) app.dlg_carga_superficial_panyo().set_referencia_panyo(val);
            break;
        case GuiEditField::CargaPanyoAnchoBandaIzq:
            app.dlg_carga_superficial_panyo().carga_mut().ancho_banda_izq_m =
                parse_pos_double(val, app.dlg_carga_superficial_panyo().carga().ancho_banda_izq_m);
            break;
        case GuiEditField::CargaPanyoAnchoBandaDer:
            app.dlg_carga_superficial_panyo().carga_mut().ancho_banda_der_m =
                parse_pos_double(val, app.dlg_carga_superficial_panyo().carga().ancho_banda_der_m);
            break;
        case GuiEditField::CargaPanyoCoefLinealA:
            try {
                app.dlg_carga_superficial_panyo().set_coeficientes_lineales(
                    std::stod(val),
                    app.dlg_carga_superficial_panyo().carga().coef_lineal_b,
                    app.dlg_carga_superficial_panyo().valor_kn_m2(),
                    app.dlg_carga_superficial_panyo().carga().ley_en_coordenadas_globales_xy);
            } catch (...) {}
            break;
        case GuiEditField::CargaPanyoCoefLinealB:
            try {
                app.dlg_carga_superficial_panyo().set_coeficientes_lineales(
                    app.dlg_carga_superficial_panyo().carga().coef_lineal_a,
                    std::stod(val),
                    app.dlg_carga_superficial_panyo().valor_kn_m2(),
                    app.dlg_carga_superficial_panyo().carga().ley_en_coordenadas_globales_xy);
            } catch (...) {}
            break;
        case GuiEditField::Viento3dVelocidadVb:
            app.dlg_generador_viento_3d().config_mut().velocidad_basica_vb_m_s =
                std::max(5.0, parse_pos_double(val, app.dlg_generador_viento_3d().config().velocidad_basica_vb_m_s));
            app.dlg_generador_viento_3d().actualizar_previsualizacion(app.obra());
            break;
        case GuiEditField::Viento3dAlturaPetoHp:
            app.dlg_generador_viento_3d().config_mut().altura_peto_cubierta_hp_m =
                parse_pos_double(val, app.dlg_generador_viento_3d().config().altura_peto_cubierta_hp_m);
            app.dlg_generador_viento_3d().actualizar_previsualizacion(app.obra());
            break;
        case GuiEditField::Viento3dOrogAlturaCrestaH:
            app.dlg_generador_viento_3d().perfil_orografico_activo_mut().altura_cresta_h_m =
                parse_pos_double(val, app.dlg_generador_viento_3d().perfil_orografico_activo().altura_cresta_h_m);
            app.dlg_generador_viento_3d().actualizar_previsualizacion(app.obra());
            break;
        case GuiEditField::Viento3dOrogLongBarloventoLu:
            app.dlg_generador_viento_3d().perfil_orografico_activo_mut().longitud_barlovento_lu_m =
                std::max(1.0, parse_pos_double(val, app.dlg_generador_viento_3d().perfil_orografico_activo().longitud_barlovento_lu_m));
            app.dlg_generador_viento_3d().actualizar_previsualizacion(app.obra());
            break;
        case GuiEditField::Viento3dOrogLongSotaventoLd:
            app.dlg_generador_viento_3d().perfil_orografico_activo_mut().longitud_sotavento_ld_m =
                std::max(1.0, parse_pos_double(val, app.dlg_generador_viento_3d().perfil_orografico_activo().longitud_sotavento_ld_m));
            app.dlg_generador_viento_3d().actualizar_previsualizacion(app.obra());
            break;
        case GuiEditField::Viento3dOrogDistanciaX:
            try {
                app.dlg_generador_viento_3d().perfil_orografico_activo_mut().distancia_edificio_x_m = std::stod(val);
                app.dlg_generador_viento_3d().actualizar_previsualizacion(app.obra());
            } catch (...) {}
            break;
        case GuiEditField::CargaLaminaValorQ:
            try { app.dlg_carga_lamina().set_valor_kn_m2_o_kn(std::stod(val)); } catch (...) {}
            break;
        case GuiEditField::CargaLaminaDirX:
            try { app.dlg_carga_lamina().carga_mut().direccion.x = std::stod(val); } catch (...) {}
            break;
        case GuiEditField::CargaLaminaDirY:
            try { app.dlg_carga_lamina().carga_mut().direccion.y = std::stod(val); } catch (...) {}
            break;
        case GuiEditField::CargaLaminaDirZ:
            try { app.dlg_carga_lamina().carga_mut().direccion.z = std::stod(val); } catch (...) {}
            break;
        case GuiEditField::CargaLaminaDTUnif:
            try { app.dlg_carga_lamina().set_delta_temp_uniforme_c(std::stod(val)); } catch (...) {}
            break;
        case GuiEditField::CargaLaminaDTGrad:
            try { app.dlg_carga_lamina().set_delta_temp_gradiente_c(std::stod(val)); } catch (...) {}
            break;
        // Fase 14 (A-038): Campos del Generador de Pórticos e Importación DXF/TXT/IFC
        case GuiEditField::WizardImportPath:
            app.wizard_nueva_obra().set_ruta_fichero_importacion(core::StringUtils::trim(val));
            break;
        case GuiEditField::WizardImportPerfil:
            app.wizard_nueva_obra().set_perfil_importacion_defecto(core::StringUtils::trim(val));
            break;
        case GuiEditField::WizardImportMaterial:
            app.wizard_nueva_obra().set_material_importacion_defecto(core::StringUtils::trim(val));
            break;
        case GuiEditField::GenPortNumPorticos:
            try { app.dlg_generador_porticos().set_numero_porticos(static_cast<std::uint32_t>(std::stoul(val))); } catch (...) {}
            break;
        case GuiEditField::GenPortSeparacionM:
            app.dlg_generador_porticos().set_separacion_porticos_m(parse_pos_double(val, app.dlg_generador_porticos().separacion_porticos_m()));
            break;
        case GuiEditField::GenPortVanoLuzM:
            app.dlg_generador_porticos().set_luz_vano_activo_m(parse_pos_double(val, app.dlg_generador_porticos().vano_activo().luz_m));
            break;
        case GuiEditField::GenPortVanoH1M:
            app.dlg_generador_porticos().set_altura_pilar_izq_vano_activo_m(parse_pos_double(val, app.dlg_generador_porticos().vano_activo().altura_pilar_izq_m));
            break;
        case GuiEditField::GenPortVanoH2M:
            app.dlg_generador_porticos().set_altura_pilar_der_vano_activo_m(parse_pos_double(val, app.dlg_generador_porticos().vano_activo().altura_pilar_der_m));
            break;
        case GuiEditField::GenPortVanoHcM:
            app.dlg_generador_porticos().set_altura_cumbrera_vano_activo_m(parse_pos_double(val, app.dlg_generador_porticos().vano_activo().altura_cumbrera_m));
            break;
        case GuiEditField::GenPortPesoCubierta:
            app.dlg_generador_porticos().set_peso_cerramiento_cubierta_kn_m2(parse_pos_double(val, app.dlg_generador_porticos().peso_cerramiento_cubierta_kn_m2()));
            break;
        case GuiEditField::GenPortPesoFachada:
            app.dlg_generador_porticos().set_peso_cerramiento_fachada_kn_m2(parse_pos_double(val, app.dlg_generador_porticos().peso_cerramiento_fachada_kn_m2()));
            break;
        case GuiEditField::GenPortSobrecargaCubierta:
            app.dlg_generador_porticos().set_sobrecarga_uso_cubierta_kn_m2(parse_pos_double(val, app.dlg_generador_porticos().sobrecarga_uso_cubierta_kn_m2()));
            break;
        case GuiEditField::GenPortSeparacionCorreasM:
            app.dlg_generador_porticos().set_separacion_correas_m(parse_pos_double(val, app.dlg_generador_porticos().separacion_correas_m()));
            break;
        case GuiEditField::GenPortAltitudNieveM:
            app.dlg_generador_porticos().set_altitud_nieve_m(parse_pos_double(val, app.dlg_generador_porticos().altitud_nieve_m()));
            break;
        case GuiEditField::GenPortCoefExposicionNieveCe:
            app.dlg_generador_porticos().set_coef_exposicion_nieve_ce(parse_pos_double(val, app.dlg_generador_porticos().coef_exposicion_nieve_ce()));
            break;
        // Fase 14 (A-039): Campos de Consulta 3D, Cimentación, Placa de Anclaje y Exportación a Disco
        case GuiEditField::Res3dEscalaDeformada:
            app.dlg_consulta_resultados_3d().set_factor_escala_deformada(
                parse_pos_double(val, app.dlg_consulta_resultados_3d().factor_escala_deformada()));
            break;
        case GuiEditField::Res3dEscalaDiagramas:
            app.dlg_consulta_resultados_3d().set_factor_escala_diagramas(
                parse_pos_double(val, app.dlg_consulta_resultados_3d().factor_escala_diagramas()));
            break;
        case GuiEditField::CimAnchoXM: {
            auto& dc = app.dlg_edicion_cimentacion();
            const double v = parse_pos_double(val, 1.20);
            if (dc.modo() == ModoElementoCimentacionModal::Zapata) {
                dc.set_dimensiones_zapata_m(v, dc.zapata().ancho_y_m, dc.zapata().canto_total_m);
            } else if (dc.modo() == ModoElementoCimentacionModal::Encepado) {
                dc.set_dimensiones_encepado_m(v, dc.encepado().ancho_y_m, dc.encepado().canto_m);
            } else {
                dc.set_dimensiones_viga_m(v, dc.viga().seccion_armado.canto_h_m);
            }
            break;
        }
        case GuiEditField::CimLargoYM: {
            auto& dc = app.dlg_edicion_cimentacion();
            const double v = parse_pos_double(val, 1.20);
            if (dc.modo() == ModoElementoCimentacionModal::Zapata) {
                dc.set_dimensiones_zapata_m(dc.zapata().ancho_x_m, v, dc.zapata().canto_total_m);
            } else if (dc.modo() == ModoElementoCimentacionModal::Encepado) {
                dc.set_dimensiones_encepado_m(dc.encepado().ancho_x_m, v, dc.encepado().canto_m);
            }
            break;
        }
        case GuiEditField::CimCantoHM: {
            auto& dc = app.dlg_edicion_cimentacion();
            const double v = parse_pos_double(val, 0.50);
            if (dc.modo() == ModoElementoCimentacionModal::Zapata) {
                dc.set_dimensiones_zapata_m(dc.zapata().ancho_x_m, dc.zapata().ancho_y_m, v);
            } else if (dc.modo() == ModoElementoCimentacionModal::Encepado) {
                dc.set_dimensiones_encepado_m(dc.encepado().ancho_x_m, dc.encepado().ancho_y_m, v);
            } else {
                dc.set_dimensiones_viga_m(dc.viga().seccion_armado.ancho_b_m, v);
            }
            break;
        }
        case GuiEditField::CimTensionAdmKpa:
            app.dlg_edicion_cimentacion().set_tension_admisible_terreno_kpa(
                parse_pos_double(val, app.dlg_edicion_cimentacion().tension_admisible_terreno_kpa()));
            break;
        case GuiEditField::CimNumBarrasX: {
            auto& dc = app.dlg_edicion_cimentacion();
            try {
                const auto n = static_cast<std::uint32_t>(std::stoul(val));
                if (dc.modo() == ModoElementoCimentacionModal::Zapata) {
                    dc.set_armado_zapata(n, dc.zapata().parrilla_inferior.diametro_x_mm,
                                         dc.zapata().parrilla_inferior.num_barras_y,
                                         dc.zapata().parrilla_inferior.diametro_y_mm);
                } else if (dc.modo() == ModoElementoCimentacionModal::Encepado) {
                    dc.set_armado_tirante_encepado(n, dc.encepado().diametro_tirante_ppal_mm);
                } else {
                    dc.set_armado_viga(n, dc.viga().seccion_armado.diametro_sup_mm,
                                       dc.viga().seccion_armado.num_barras_inf,
                                       dc.viga().seccion_armado.diametro_inf_mm,
                                       dc.viga().seccion_armado.diametro_estribos_mm,
                                       dc.viga().seccion_armado.separacion_estribos_m);
                }
            } catch (...) {}
            break;
        }
        case GuiEditField::CimDiametroXMm: {
            auto& dc = app.dlg_edicion_cimentacion();
            const double d = parse_pos_double(val, 12.0);
            if (dc.modo() == ModoElementoCimentacionModal::Zapata) {
                dc.set_armado_zapata(dc.zapata().parrilla_inferior.num_barras_x, d,
                                     dc.zapata().parrilla_inferior.num_barras_y,
                                     dc.zapata().parrilla_inferior.diametro_y_mm);
            } else if (dc.modo() == ModoElementoCimentacionModal::Encepado) {
                dc.set_armado_tirante_encepado(dc.encepado().num_barras_tirante_ppal, d);
            } else {
                dc.set_armado_viga(dc.viga().seccion_armado.num_barras_sup, d,
                                   dc.viga().seccion_armado.num_barras_inf,
                                   dc.viga().seccion_armado.diametro_inf_mm,
                                   dc.viga().seccion_armado.diametro_estribos_mm,
                                   dc.viga().seccion_armado.separacion_estribos_m);
            }
            break;
        }
        case GuiEditField::CimNumBarrasY: {
            auto& dc = app.dlg_edicion_cimentacion();
            try {
                const auto n = static_cast<std::uint32_t>(std::stoul(val));
                if (dc.modo() == ModoElementoCimentacionModal::Zapata) {
                    dc.set_armado_zapata(dc.zapata().parrilla_inferior.num_barras_x,
                                         dc.zapata().parrilla_inferior.diametro_x_mm,
                                         n, dc.zapata().parrilla_inferior.diametro_y_mm);
                } else if (dc.modo() == ModoElementoCimentacionModal::VigaCimentacion) {
                    dc.set_armado_viga(dc.viga().seccion_armado.num_barras_sup,
                                       dc.viga().seccion_armado.diametro_sup_mm,
                                       n, dc.viga().seccion_armado.diametro_inf_mm,
                                       dc.viga().seccion_armado.diametro_estribos_mm,
                                       dc.viga().seccion_armado.separacion_estribos_m);
                }
            } catch (...) {}
            break;
        }
        case GuiEditField::CimDiametroYMm: {
            auto& dc = app.dlg_edicion_cimentacion();
            const double d = parse_pos_double(val, 12.0);
            if (dc.modo() == ModoElementoCimentacionModal::Zapata) {
                dc.set_armado_zapata(dc.zapata().parrilla_inferior.num_barras_x,
                                     dc.zapata().parrilla_inferior.diametro_x_mm,
                                     dc.zapata().parrilla_inferior.num_barras_y, d);
            } else if (dc.modo() == ModoElementoCimentacionModal::VigaCimentacion) {
                dc.set_armado_viga(dc.viga().seccion_armado.num_barras_sup,
                                   dc.viga().seccion_armado.diametro_sup_mm,
                                   dc.viga().seccion_armado.num_barras_inf, d,
                                   dc.viga().seccion_armado.diametro_estribos_mm,
                                   dc.viga().seccion_armado.separacion_estribos_m);
            }
            break;
        }
        case GuiEditField::PlacaAnchoXMm: {
            auto& dp = app.dlg_edicion_placa_anclaje();
            dp.set_dimensiones_placa_mm(parse_pos_double(val, dp.placa().ancho_lx_mm),
                                        dp.placa().largo_ly_mm, dp.placa().espesor_e_mm);
            break;
        }
        case GuiEditField::PlacaLargoYMm: {
            auto& dp = app.dlg_edicion_placa_anclaje();
            dp.set_dimensiones_placa_mm(dp.placa().ancho_lx_mm,
                                        parse_pos_double(val, dp.placa().largo_ly_mm),
                                        dp.placa().espesor_e_mm);
            break;
        }
        case GuiEditField::PlacaEspesorMm: {
            auto& dp = app.dlg_edicion_placa_anclaje();
            dp.set_dimensiones_placa_mm(dp.placa().ancho_lx_mm, dp.placa().largo_ly_mm,
                                        parse_pos_double(val, dp.placa().espesor_e_mm));
            break;
        }
        case GuiEditField::PlacaNumPernos: {
            auto& dp = app.dlg_edicion_placa_anclaje();
            try {
                dp.set_pernos(static_cast<std::uint32_t>(std::stoul(val)),
                              dp.diametro_perno_mm(), dp.longitud_perno_mm());
            } catch (...) {}
            break;
        }
        case GuiEditField::PlacaDiamPernoMm: {
            auto& dp = app.dlg_edicion_placa_anclaje();
            dp.set_pernos(dp.num_pernos_edicion(),
                          parse_pos_double(val, dp.diametro_perno_mm()),
                          dp.longitud_perno_mm());
            break;
        }
        case GuiEditField::PlacaLongPernoMm: {
            auto& dp = app.dlg_edicion_placa_anclaje();
            dp.set_pernos(dp.num_pernos_edicion(),
                          dp.diametro_perno_mm(),
                          parse_pos_double(val, dp.longitud_perno_mm()));
            break;
        }
        case GuiEditField::PlacaSoldAlasMm: {
            auto& dp = app.dlg_edicion_placa_anclaje();
            dp.set_gargantas_soldadura_mm(parse_pos_double(val, dp.placa().garganta_soldadura_alas_mm),
                                          dp.placa().garganta_soldadura_alma_mm);
            break;
        }
        case GuiEditField::PlacaSoldAlmaMm: {
            auto& dp = app.dlg_edicion_placa_anclaje();
            dp.set_gargantas_soldadura_mm(dp.placa().garganta_soldadura_alas_mm,
                                          parse_pos_double(val, dp.placa().garganta_soldadura_alma_mm));
            break;
        }
        case GuiEditField::ExportRutaFichero:
            app.dlg_exportacion_fichero().set_ruta_fichero_salida(val);
            break;
        case GuiEditField::ExportEscalaPlano:
            app.dlg_exportacion_fichero().set_escala_plano(
                parse_pos_double(val, app.dlg_exportacion_fichero().escala_plano()));
            break;
        // Fase 15 (A-040 / A-041): Campos de Editores de Pilares H.A., Vigas H.A., Uniones Metálicas y Gestión `.ed3`
        case GuiEditField::PilarAnchoXM: {
            auto& dp = app.dlg_editor_pilar_hormigon();
            dp.set_dimensiones_seccion_m(parse_pos_double(val, dp.tramo_activo().ancho_x_m),
                                         dp.tramo_activo().ancho_y_m);
            dp.recalcular_en_vivo(app.obra(), app.last_solver_summary());
            break;
        }
        case GuiEditField::PilarAnchoYM: {
            auto& dp = app.dlg_editor_pilar_hormigon();
            dp.set_dimensiones_seccion_m(dp.tramo_activo().ancho_x_m,
                                         parse_pos_double(val, dp.tramo_activo().ancho_y_m));
            dp.recalcular_en_vivo(app.obra(), app.last_solver_summary());
            break;
        }
        case GuiEditField::PilarNumEsquinas: {
            auto& dp = app.dlg_editor_pilar_hormigon();
            try {
                dp.set_armado_esquinas(static_cast<std::uint32_t>(std::stoul(val)),
                                       dp.armado_activo().diametro_esquina_mm);
                dp.recalcular_en_vivo(app.obra(), app.last_solver_summary());
            } catch (...) {}
            break;
        }
        case GuiEditField::PilarDiamEsquinaMm: {
            auto& dp = app.dlg_editor_pilar_hormigon();
            try {
                dp.set_armado_esquinas(dp.armado_activo().num_barras_esquina,
                                       static_cast<std::uint32_t>(std::stoul(val)));
                dp.recalcular_en_vivo(app.obra(), app.last_solver_summary());
            } catch (...) {}
            break;
        }
        case GuiEditField::PilarNumCaraX: {
            auto& dp = app.dlg_editor_pilar_hormigon();
            try {
                const auto& a = dp.armado_activo();
                dp.set_armado_caras(static_cast<std::uint32_t>(std::stoul(val)), a.diametro_cara_x_mm,
                                    a.num_barras_cara_y, a.diametro_cara_y_mm);
                dp.recalcular_en_vivo(app.obra(), app.last_solver_summary());
            } catch (...) {}
            break;
        }
        case GuiEditField::PilarDiamCaraXMm: {
            auto& dp = app.dlg_editor_pilar_hormigon();
            try {
                const auto& a = dp.armado_activo();
                dp.set_armado_caras(a.num_barras_cara_x, static_cast<std::uint32_t>(std::stoul(val)),
                                    a.num_barras_cara_y, a.diametro_cara_y_mm);
                dp.recalcular_en_vivo(app.obra(), app.last_solver_summary());
            } catch (...) {}
            break;
        }
        case GuiEditField::PilarNumCaraY: {
            auto& dp = app.dlg_editor_pilar_hormigon();
            try {
                const auto& a = dp.armado_activo();
                dp.set_armado_caras(a.num_barras_cara_x, a.diametro_cara_x_mm,
                                    static_cast<std::uint32_t>(std::stoul(val)), a.diametro_cara_y_mm);
                dp.recalcular_en_vivo(app.obra(), app.last_solver_summary());
            } catch (...) {}
            break;
        }
        case GuiEditField::PilarDiamCaraYMm: {
            auto& dp = app.dlg_editor_pilar_hormigon();
            try {
                const auto& a = dp.armado_activo();
                dp.set_armado_caras(a.num_barras_cara_x, a.diametro_cara_x_mm,
                                    a.num_barras_cara_y, static_cast<std::uint32_t>(std::stoul(val)));
                dp.recalcular_en_vivo(app.obra(), app.last_solver_summary());
            } catch (...) {}
            break;
        }
        case GuiEditField::PilarDiamEstriboMm: {
            auto& dp = app.dlg_editor_pilar_hormigon();
            try {
                const auto& a = dp.armado_activo();
                dp.set_estribos(static_cast<std::uint32_t>(std::stoul(val)),
                                a.separacion_zona_central_cm, a.separacion_zona_critica_cm,
                                a.num_ramas_x, a.num_ramas_y);
                dp.recalcular_en_vivo(app.obra(), app.last_solver_summary());
            } catch (...) {}
            break;
        }
        case GuiEditField::PilarSepCentralCm: {
            auto& dp = app.dlg_editor_pilar_hormigon();
            const auto& a = dp.armado_activo();
            dp.set_estribos(a.diametro_estribo_mm,
                            parse_pos_double(val, a.separacion_zona_central_cm),
                            a.separacion_zona_critica_cm, a.num_ramas_x, a.num_ramas_y);
            dp.recalcular_en_vivo(app.obra(), app.last_solver_summary());
            break;
        }
        case GuiEditField::PilarSepCriticaCm: {
            auto& dp = app.dlg_editor_pilar_hormigon();
            const auto& a = dp.armado_activo();
            dp.set_estribos(a.diametro_estribo_mm, a.separacion_zona_central_cm,
                            parse_pos_double(val, a.separacion_zona_critica_cm),
                            a.num_ramas_x, a.num_ramas_y);
            dp.recalcular_en_vivo(app.obra(), app.last_solver_summary());
            break;
        }
        case GuiEditField::VigaAnchoBM: {
            auto& dv = app.dlg_editor_viga_hormigon();
            dv.set_dimensiones_seccion_m(parse_pos_double(val, dv.vano_activo().ancho_alma_b_m),
                                         dv.vano_activo().canto_total_h_m);
            dv.recalcular_en_vivo(app.obra(), app.last_solver_summary());
            break;
        }
        case GuiEditField::VigaCantoHM: {
            auto& dv = app.dlg_editor_viga_hormigon();
            dv.set_dimensiones_seccion_m(dv.vano_activo().ancho_alma_b_m,
                                         parse_pos_double(val, dv.vano_activo().canto_total_h_m));
            dv.recalcular_en_vivo(app.obra(), app.last_solver_summary());
            break;
        }
        case GuiEditField::VigaNumMontajeSup: {
            auto& dv = app.dlg_editor_viga_hormigon();
            try {
                const auto& a = dv.armado_activo();
                dv.set_armadura_montaje(static_cast<std::uint32_t>(std::stoul(val)), a.diametro_montaje_sup_mm,
                                        a.num_montaje_inf, a.diametro_montaje_inf_mm);
                dv.recalcular_en_vivo(app.obra(), app.last_solver_summary());
            } catch (...) {}
            break;
        }
        case GuiEditField::VigaDiamMontajeSupMm: {
            auto& dv = app.dlg_editor_viga_hormigon();
            try {
                const auto& a = dv.armado_activo();
                dv.set_armadura_montaje(a.num_montaje_sup, static_cast<std::uint32_t>(std::stoul(val)),
                                        a.num_montaje_inf, a.diametro_montaje_inf_mm);
                dv.recalcular_en_vivo(app.obra(), app.last_solver_summary());
            } catch (...) {}
            break;
        }
        case GuiEditField::VigaNumMontajeInf: {
            auto& dv = app.dlg_editor_viga_hormigon();
            try {
                const auto& a = dv.armado_activo();
                dv.set_armadura_montaje(a.num_montaje_sup, a.diametro_montaje_sup_mm,
                                        static_cast<std::uint32_t>(std::stoul(val)), a.diametro_montaje_inf_mm);
                dv.recalcular_en_vivo(app.obra(), app.last_solver_summary());
            } catch (...) {}
            break;
        }
        case GuiEditField::VigaDiamMontajeInfMm: {
            auto& dv = app.dlg_editor_viga_hormigon();
            try {
                const auto& a = dv.armado_activo();
                dv.set_armadura_montaje(a.num_montaje_sup, a.diametro_montaje_sup_mm,
                                        a.num_montaje_inf, static_cast<std::uint32_t>(std::stoul(val)));
                dv.recalcular_en_vivo(app.obra(), app.last_solver_summary());
            } catch (...) {}
            break;
        }
        case GuiEditField::VigaNumRefSupIzq: {
            auto& dv = app.dlg_editor_viga_hormigon();
            try {
                const auto& a = dv.armado_activo();
                dv.set_refuerzos_negativos(static_cast<std::uint32_t>(std::stoul(val)), a.diametro_ref_sup_izq_mm, a.longitud_ref_sup_izq_m,
                                           a.num_ref_sup_der, a.diametro_ref_sup_der_mm, a.longitud_ref_sup_der_m);
                dv.recalcular_en_vivo(app.obra(), app.last_solver_summary());
            } catch (...) {}
            break;
        }
        case GuiEditField::VigaDiamRefSupIzqMm: {
            auto& dv = app.dlg_editor_viga_hormigon();
            try {
                const auto& a = dv.armado_activo();
                dv.set_refuerzos_negativos(a.num_ref_sup_izq, static_cast<std::uint32_t>(std::stoul(val)), a.longitud_ref_sup_izq_m,
                                           a.num_ref_sup_der, a.diametro_ref_sup_der_mm, a.longitud_ref_sup_der_m);
                dv.recalcular_en_vivo(app.obra(), app.last_solver_summary());
            } catch (...) {}
            break;
        }
        case GuiEditField::VigaNumRefSupDer: {
            auto& dv = app.dlg_editor_viga_hormigon();
            try {
                const auto& a = dv.armado_activo();
                dv.set_refuerzos_negativos(a.num_ref_sup_izq, a.diametro_ref_sup_izq_mm, a.longitud_ref_sup_izq_m,
                                           static_cast<std::uint32_t>(std::stoul(val)), a.diametro_ref_sup_der_mm, a.longitud_ref_sup_der_m);
                dv.recalcular_en_vivo(app.obra(), app.last_solver_summary());
            } catch (...) {}
            break;
        }
        case GuiEditField::VigaDiamRefSupDerMm: {
            auto& dv = app.dlg_editor_viga_hormigon();
            try {
                const auto& a = dv.armado_activo();
                dv.set_refuerzos_negativos(a.num_ref_sup_izq, a.diametro_ref_sup_izq_mm, a.longitud_ref_sup_izq_m,
                                           a.num_ref_sup_der, static_cast<std::uint32_t>(std::stoul(val)), a.longitud_ref_sup_der_m);
                dv.recalcular_en_vivo(app.obra(), app.last_solver_summary());
            } catch (...) {}
            break;
        }
        case GuiEditField::VigaNumRefInfVano: {
            auto& dv = app.dlg_editor_viga_hormigon();
            try {
                dv.set_refuerzo_positivo_vano(static_cast<std::uint32_t>(std::stoul(val)),
                                              dv.armado_activo().diametro_ref_inf_vano_mm);
                dv.recalcular_en_vivo(app.obra(), app.last_solver_summary());
            } catch (...) {}
            break;
        }
        case GuiEditField::VigaDiamRefInfVanoMm: {
            auto& dv = app.dlg_editor_viga_hormigon();
            try {
                dv.set_refuerzo_positivo_vano(dv.armado_activo().num_ref_inf_vano,
                                              static_cast<std::uint32_t>(std::stoul(val)));
                dv.recalcular_en_vivo(app.obra(), app.last_solver_summary());
            } catch (...) {}
            break;
        }
        case GuiEditField::VigaNumPielCara: {
            auto& dv = app.dlg_editor_viga_hormigon();
            try {
                dv.set_armadura_piel(static_cast<std::uint32_t>(std::stoul(val)),
                                     dv.armado_activo().diametro_piel_mm);
                dv.recalcular_en_vivo(app.obra(), app.last_solver_summary());
            } catch (...) {}
            break;
        }
        case GuiEditField::VigaDiamPielMm: {
            auto& dv = app.dlg_editor_viga_hormigon();
            try {
                dv.set_armadura_piel(dv.armado_activo().num_barras_piel_por_cara,
                                     static_cast<std::uint32_t>(std::stoul(val)));
                dv.recalcular_en_vivo(app.obra(), app.last_solver_summary());
            } catch (...) {}
            break;
        }
        case GuiEditField::VigaDiamEstriboMm: {
            auto& dv = app.dlg_editor_viga_hormigon();
            try {
                const auto& a = dv.armado_activo();
                dv.set_estribos(static_cast<std::uint32_t>(std::stoul(val)),
                                a.num_ramas_estribo, a.sep_extremo_izq_cm, a.sep_central_cm);
                dv.recalcular_en_vivo(app.obra(), app.last_solver_summary());
            } catch (...) {}
            break;
        }
        case GuiEditField::VigaSepExtremosCm: {
            auto& dv = app.dlg_editor_viga_hormigon();
            const auto& a = dv.armado_activo();
            dv.set_estribos(a.diametro_estribo_mm, a.num_ramas_estribo,
                            parse_pos_double(val, a.sep_extremo_izq_cm), a.sep_central_cm);
            dv.recalcular_en_vivo(app.obra(), app.last_solver_summary());
            break;
        }
        case GuiEditField::VigaSepCentralCm: {
            auto& dv = app.dlg_editor_viga_hormigon();
            const auto& a = dv.armado_activo();
            dv.set_estribos(a.diametro_estribo_mm, a.num_ramas_estribo,
                            a.sep_extremo_izq_cm, parse_pos_double(val, a.sep_central_cm));
            dv.recalcular_en_vivo(app.obra(), app.last_solver_summary());
            break;
        }
        case GuiEditField::UnionChapaAnchoMm: {
            auto& du = app.dlg_editor_union_metalica();
            du.set_chapa_frontal_mm(parse_pos_double(val, du.chapa_ancho_mm()),
                                    du.chapa_alto_mm(), du.chapa_espesor_mm());
            du.comprobar_en_vivo(app.obra(), app.last_solver_summary());
            break;
        }
        case GuiEditField::UnionChapaAltoMm: {
            auto& du = app.dlg_editor_union_metalica();
            du.set_chapa_frontal_mm(du.chapa_ancho_mm(),
                                    parse_pos_double(val, du.chapa_alto_mm()),
                                    du.chapa_espesor_mm());
            du.comprobar_en_vivo(app.obra(), app.last_solver_summary());
            break;
        }
        case GuiEditField::UnionChapaEspesorMm: {
            auto& du = app.dlg_editor_union_metalica();
            du.set_chapa_frontal_mm(du.chapa_ancho_mm(), du.chapa_alto_mm(),
                                    parse_pos_double(val, du.chapa_espesor_mm()));
            du.comprobar_en_vivo(app.obra(), app.last_solver_summary());
            break;
        }
        case GuiEditField::UnionFilasTornillos: {
            auto& du = app.dlg_editor_union_metalica();
            try {
                du.set_tornilleria(du.diametro_tornillo(), du.clase_tornillo(),
                                   static_cast<std::uint32_t>(std::stoul(val)),
                                   du.columnas_tornillos(), du.tornillos_pretensados());
                du.comprobar_en_vivo(app.obra(), app.last_solver_summary());
            } catch (...) {}
            break;
        }
        case GuiEditField::UnionColsTornillos: {
            auto& du = app.dlg_editor_union_metalica();
            try {
                du.set_tornilleria(du.diametro_tornillo(), du.clase_tornillo(),
                                   du.filas_tornillos(),
                                   static_cast<std::uint32_t>(std::stoul(val)),
                                   du.tornillos_pretensados());
                du.comprobar_en_vivo(app.obra(), app.last_solver_summary());
            } catch (...) {}
            break;
        }
        case GuiEditField::UnionGargantaSoldMm: {
            auto& du = app.dlg_editor_union_metalica();
            du.set_garganta_soldadura_mm(parse_pos_double(val, du.garganta_soldadura_mm()));
            du.comprobar_en_vivo(app.obra(), app.last_solver_summary());
            break;
        }
        case GuiEditField::Ed3RutaFichero:
            app.dlg_gestion_archivos_ed3().set_ruta_fichero_ed3(val);
            break;
        case GuiEditField::Ed3DescripcionObra:
            app.dlg_gestion_archivos_ed3().set_descripcion_obra(val);
            break;
        case GuiEditField::RejillaPasoXM: {
            auto& dr = app.dlg_rejilla_trabajo();
            dr.set_pasos_m(parse_pos_double(val, dr.paso_x_m()), dr.paso_y_m());
            break;
        }
        case GuiEditField::RejillaPasoYM: {
            auto& dr = app.dlg_rejilla_trabajo();
            dr.set_pasos_m(dr.paso_x_m(), parse_pos_double(val, dr.paso_y_m()));
            break;
        }
        case GuiEditField::RejillaNumLineasX: {
            auto& dr = app.dlg_rejilla_trabajo();
            try { dr.set_num_lineas(static_cast<std::uint32_t>(std::stoul(val)), dr.num_lineas_y()); } catch (...) {}
            break;
        }
        case GuiEditField::RejillaNumLineasY: {
            auto& dr = app.dlg_rejilla_trabajo();
            try { dr.set_num_lineas(dr.num_lineas_x(), static_cast<std::uint32_t>(std::stoul(val))); } catch (...) {}
            break;
        }
        case GuiEditField::PushoverNudoCtrlId: {
            try { app.dlg_pushover_capacidad().set_nudo_control_id(static_cast<std::uint32_t>(std::stoul(val))); } catch (...) {}
            break;
        }
        case GuiEditField::PushoverNumPasos: {
            try { app.dlg_pushover_capacidad().set_num_pasos(static_cast<std::uint32_t>(std::stoul(val))); } catch (...) {}
            break;
        }
        case GuiEditField::PushoverDespMaxM: {
            app.dlg_pushover_capacidad().set_desplazamiento_objetivo_max_m(
                parse_pos_double(val, app.dlg_pushover_capacidad().desplazamiento_objetivo_max_m()));
            break;
        }
        case GuiEditField::FuegoEspesorRevMm: {
            app.dlg_resistencia_fuego().set_espesor_revestimiento_mm(
                parse_pos_double(val, app.dlg_resistencia_fuego().espesor_revestimiento_mm()));
            break;
        }
        case GuiEditField::FuegoTempCriticaBarraC: {
            app.dlg_resistencia_fuego().set_temperatura_critica_c(
                parse_pos_double(val, app.dlg_resistencia_fuego().temperatura_critica_c()));
            break;
        }
        case GuiEditField::OpcCimRecInfMm: {
            app.dlg_opciones_cimentacion().opciones_mut().recubrimiento_inferior_mm =
                parse_pos_double(val, app.dlg_opciones_cimentacion().opciones().recubrimiento_inferior_mm);
            break;
        }
        case GuiEditField::OpcCimRecLatMm: {
            const double v = parse_pos_double(val, app.dlg_opciones_cimentacion().opciones().recubrimiento_lateral_mm);
            app.dlg_opciones_cimentacion().opciones_mut().recubrimiento_lateral_mm = v;
            app.dlg_opciones_cimentacion().opciones_mut().recubrimiento_superior_mm = v;
            break;
        }
        case GuiEditField::OpcCimLimpiezaM: {
            app.dlg_opciones_cimentacion().opciones_mut().espesor_hormigon_limpieza_m =
                parse_pos_double(val, app.dlg_opciones_cimentacion().opciones().espesor_hormigon_limpieza_m);
            break;
        }
        case GuiEditField::OpcCimMermaPct: {
            app.dlg_opciones_cimentacion().opciones_mut().porcentaje_mermas_acero =
                parse_pos_double(val, app.dlg_opciones_cimentacion().opciones().porcentaje_mermas_acero);
            break;
        }
        default:
            break;
    }
    ctx->active_edit_field = GuiEditField::None;
    ctx->edit_replace_on_first_char = false;
}

void BeginEditField(Win32GuiContext* ctx, GuiEditField field, std::string initial_text) {
    CommitActiveEditField(ctx);
    ctx->open_dropdown = GuiDropdownId::None;
    ctx->active_edit_field = field;
    ctx->edit_buffer = std::move(initial_text);
    ctx->edit_replace_on_first_char = true;
}

void HandleHitAction(Win32GuiContext* ctx, const std::string& action, const RectPx& hit_rc = {}) {
    if (!ctx || !ctx->app) return;
    auto& app = *ctx->app;
    auto& dlg = app.dlg_datos_generales();
    auto& dg = dlg.draft_mut();

    // 1. Selección de un elemento del desplegable activo (ComboBox)
    if (action.rfind("DD_PICK_", 0) == 0) {
        const std::size_t idx = static_cast<std::size_t>(std::stoul(action.substr(8)));
        const GuiDropdownId dd = ctx->open_dropdown;
        ctx->open_dropdown = GuiDropdownId::None;
        switch (dd) {
            case GuiDropdownId::AceroLaminado: {
                const auto& list = dlg.catalogo_aceros_laminados();
                if (idx < list.size()) dlg.seleccionar_acero_laminado(list[idx]);
                break;
            }
            case GuiDropdownId::AceroConformado: {
                const auto& list = dlg.catalogo_aceros_conformados();
                if (idx < list.size()) dlg.seleccionar_acero_conformado(list[idx]);
                break;
            }
            case GuiDropdownId::HormigonPerfil: {
                const auto& list = dlg.catalogo_hormigones();
                if (idx < list.size()) dlg.seleccionar_hormigon_estructural(list[idx]);
                break;
            }
            case GuiDropdownId::HormigonPilares: {
                const auto& list = dlg.catalogo_hormigones();
                if (idx < list.size()) dg.hormigon_pilares = list[idx];
                break;
            }
            case GuiDropdownId::HormigonVigas: {
                const auto& list = dlg.catalogo_hormigones();
                if (idx < list.size()) dg.hormigon_vigas = list[idx];
                break;
            }
            case GuiDropdownId::HormigonCimentacion: {
                const auto& list = dlg.catalogo_hormigones();
                if (idx < list.size()) dg.hormigon_cimentacion = list[idx];
                break;
            }
            case GuiDropdownId::AceroBarras: {
                const auto& list = dlg.catalogo_aceros_barras();
                if (idx < list.size()) dlg.seleccionar_acero_barras(list[idx]);
                break;
            }
            case GuiDropdownId::AridoHormigon: {
                const auto& list = dlg.catalogo_aridos();
                if (idx < list.size()) dlg.seleccionar_arido(list[idx]);
                break;
            }
            case GuiDropdownId::AmbienteVigas: {
                const auto& list = dlg.catalogo_ambientes();
                if (idx < list.size()) dlg.seleccionar_ambiente_vigas(list[idx]);
                break;
            }
            case GuiDropdownId::NormaHormigon: {
                const auto& list = codes::NormativaEngine::catalogo_normas(codes::FamiliaNormativa::Hormigon);
                if (idx < list.size()) dlg.seleccionar_norma_familia(codes::FamiliaNormativa::Hormigon, list[idx].nombre_visible);
                break;
            }
            case GuiDropdownId::NormaAceroLaminado: {
                const auto& list = codes::NormativaEngine::catalogo_normas(codes::FamiliaNormativa::AceroLaminado);
                if (idx < list.size()) dlg.seleccionar_norma_familia(codes::FamiliaNormativa::AceroLaminado, list[idx].nombre_visible);
                break;
            }
            case GuiDropdownId::NormaAceroConformado: {
                const auto& list = codes::NormativaEngine::catalogo_normas(codes::FamiliaNormativa::AceroConformado);
                if (idx < list.size()) dlg.seleccionar_norma_familia(codes::FamiliaNormativa::AceroConformado, list[idx].nombre_visible);
                break;
            }
            case GuiDropdownId::NormaMadera: {
                const auto& list = codes::NormativaEngine::catalogo_normas(codes::FamiliaNormativa::Madera);
                if (idx < list.size()) dlg.seleccionar_norma_familia(codes::FamiliaNormativa::Madera, list[idx].nombre_visible);
                break;
            }
            case GuiDropdownId::NormaAluminio: {
                const auto& list = codes::NormativaEngine::catalogo_normas(codes::FamiliaNormativa::Aluminio);
                if (idx < list.size()) dlg.seleccionar_norma_familia(codes::FamiliaNormativa::Aluminio, list[idx].nombre_visible);
                break;
            }
            case GuiDropdownId::NormaSismo: {
                const std::string list[] = {"NCSE-02", "Eurocódigo 8 (EN 1998-1)", "ASCE 7-22", "CFE Sismo (México)"};
                if (idx < 4) dg.norma_sismo = list[idx];
                break;
            }
            case GuiDropdownId::MaderaClase: {
                const auto& list = dlg.catalogo_maderas();
                if (idx < list.size()) dlg.seleccionar_madera(list[idx]);
                break;
            }
            case GuiDropdownId::MaderaServicio: {
                const auto& list = dlg.catalogo_clases_servicio_madera();
                if (idx < list.size()) dlg.seleccionar_clase_servicio_madera(list[idx]);
                break;
            }
            case GuiDropdownId::AluminioAleacion: {
                const auto& list = dlg.catalogo_aluminios();
                if (idx < list.size()) dlg.seleccionar_aluminio(list[idx]);
                break;
            }
            case GuiDropdownId::FuegoResistenciaMin: {
                const std::string list[] = {"R 15", "R 30", "R 45", "R 60", "R 90", "R 120", "R 180", "R 240"};
                if (idx < 8) {
                    dg.clase_resistencia_fuego = list[idx];
                    dlg.config_fuego_mut().resistencia_requerida = static_cast<codes::ClaseResistenciaFuego>(idx);
                }
                break;
            }
            case GuiDropdownId::EstadosLimiteNieve: {
                const std::string list[] = {"Altitud <= 1000 m", "Altitud > 1000 m", "Sin sobrecarga de nieve"};
                if (idx < 3) {
                    dg.estados_limite.categoria_uso_nieve = list[idx];
                    dlg.dialogo_estados_limite().config_mut().categoria_uso_nieve = list[idx];
                }
                break;
            }
            case GuiDropdownId::BarraDescSerie: {
                const auto list = app.dlg_describir_barra().list_available_series(app.obra());
                if (idx < list.size()) app.dlg_describir_barra().seleccionar_serie(app.obra(), list[idx]);
                break;
            }
            case GuiDropdownId::BarraDescPerfil: {
                const auto list = app.dlg_describir_barra().list_available_profiles(app.obra());
                if (idx < list.size()) app.dlg_describir_barra().seleccionar_perfil(app.obra(), list[idx]);
                break;
            }
            case GuiDropdownId::BarraDescMaterial: {
                const auto list = app.dlg_describir_barra().list_available_materials();
                if (idx < list.size()) app.dlg_describir_barra().seleccionar_material(list[idx]);
                break;
            }
            case GuiDropdownId::BarraDescDisposicionCompuesta: {
                if (idx <= 8) {
                    app.dlg_describir_barra().set_disposicion_compuesta(
                        static_cast<model::DisposicionCompuestaPerfil>(idx));
                }
                break;
            }
            case GuiDropdownId::CargaNudoHipotesis: {
                const auto& hips = app.obra().estructura().hipotesis;
                if (idx < hips.size()) {
                    app.dlg_carga_nudo().set_hipotesis_id(hips[idx].id);
                }
                break;
            }
            case GuiDropdownId::CargaBarraHipotesis: {
                const auto& hips = app.obra().estructura().hipotesis;
                if (idx < hips.size()) {
                    app.dlg_carga_barra().set_hipotesis_id(hips[idx].id);
                }
                break;
            }
            case GuiDropdownId::CargaBarraTipo: {
                if (idx <= 6) {
                    app.dlg_carga_barra().set_tipo(static_cast<model::TipoCargaBarra>(idx));
                }
                break;
            }
            case GuiDropdownId::CargaPanyoHipotesis: {
                const auto& hips = app.obra().estructura().hipotesis;
                if (idx < hips.size()) {
                    app.dlg_carga_superficial_panyo().set_hipotesis_id(hips[idx].id);
                }
                break;
            }
            case GuiDropdownId::CargaPanyoAmbito: {
                if (idx <= 5) {
                    app.dlg_carga_superficial_panyo().set_ambito(
                        static_cast<model::AmbitoCargaSuperficial>(idx));
                }
                break;
            }
            case GuiDropdownId::CargaPanyoModoLey: {
                if (idx <= 3) {
                    app.dlg_carga_superficial_panyo().set_modo_ley_variable(
                        static_cast<model::ModoLeyVariableCargaSuperficial>(idx));
                }
                break;
            }
            case GuiDropdownId::CargaLaminaHipotesis: {
                const auto& hips = app.obra().estructura().hipotesis;
                if (idx < hips.size()) {
                    app.dlg_carga_lamina().set_hipotesis_id(hips[idx].id);
                }
                break;
            }
            case GuiDropdownId::CargaLaminaTipo: {
                if (idx <= 4) {
                    app.dlg_carga_lamina().set_tipo(static_cast<model::TipoCargaLamina>(idx));
                }
                break;
            }
            case GuiDropdownId::GenPortTipologiaVano: {
                if (idx <= 2) {
                    app.dlg_generador_porticos().set_tipologia_vano_activo(
                        static_cast<codes::TipologiaVanoPortico>(idx));
                }
                break;
            }
            case GuiDropdownId::GenPortSerieCorreas: {
                const char* series[] = {"ZF", "CF", "IPE"};
                if (idx < 3) app.dlg_generador_porticos().set_serie_correas(series[idx]);
                break;
            }
            case GuiDropdownId::GenPortAceroCorreas: {
                const char* aceros[] = {"S235", "S275", "S355"};
                if (idx < 3) app.dlg_generador_porticos().set_acero_correas(aceros[idx]);
                break;
            }
            case GuiDropdownId::GenPortFijacionCorreas: {
                if (idx <= 2) {
                    app.dlg_generador_porticos().set_fijacion_correas(
                        static_cast<codes::TipoFijacionCorrea>(idx));
                }
                break;
            }
            case GuiDropdownId::GenPortZonaNieve: {
                if (idx < 6) {
                    app.dlg_generador_porticos().set_zona_nieve(static_cast<std::uint8_t>(idx + 1));
                }
                break;
            }
            case GuiDropdownId::GenPortZonaViento: {
                if (idx < 3) {
                    app.dlg_generador_porticos().set_zona_viento(
                        static_cast<codes::ZonaEolicaCte>(idx));
                }
                break;
            }
            case GuiDropdownId::GenPortAsperezaViento: {
                if (idx < 4) {
                    app.dlg_generador_porticos().set_grado_aspereza_viento(
                        static_cast<codes::GradoAsperezaEntorno>(idx));
                }
                break;
            }
            case GuiDropdownId::Res3dMagnitudLamina: {
                const cad::MagnitudIsovalorLamina mags[] = {
                    cad::MagnitudIsovalorLamina::Tension_VonMises_Max,
                    cad::MagnitudIsovalorLamina::Desplazamiento_Total,
                    cad::MagnitudIsovalorLamina::Esfuerzo_Nx,
                    cad::MagnitudIsovalorLamina::Momento_Mx,
                    cad::MagnitudIsovalorLamina::Cuantia_WoodArmer_InfX,
                    cad::MagnitudIsovalorLamina::Cuantia_WoodArmer_SupX
                };
                if (idx < 6) {
                    app.dlg_consulta_resultados_3d().set_magnitud_isovalor_lamina(mags[idx]);
                }
                break;
            }
            case GuiDropdownId::ExportFormatoFichero: {
                if (idx <= 14) {
                    app.dlg_exportacion_fichero().set_formato(
                        static_cast<FormatoExportacionUnificado>(idx));
                }
                break;
            }
            case GuiDropdownId::UnionDiametroTornillo: {
                const auto& diams = DialogoEditorUnionMetalica::diametros_tornillos_disponibles();
                if (idx < diams.size()) {
                    auto& du = app.dlg_editor_union_metalica();
                    du.set_tornilleria(diams[idx], du.clase_tornillo(),
                                       du.filas_tornillos(), du.columnas_tornillos(),
                                       du.tornillos_pretensados());
                    du.comprobar_en_vivo(app.obra(), app.last_solver_summary());
                }
                break;
            }
            case GuiDropdownId::FuegoClaseResistencia: {
                const auto& clases = DialogoResistenciaFuego::clases_resistencia_disponibles();
                if (idx < clases.size()) {
                    app.dlg_resistencia_fuego().set_clase_resistencia(clases[idx]);
                }
                break;
            }
            case GuiDropdownId::FuegoTipoRevestimiento: {
                const auto& revs = DialogoResistenciaFuego::revestimientos_disponibles();
                if (idx < revs.size()) {
                    app.dlg_resistencia_fuego().set_tipo_revestimiento(revs[idx]);
                }
                break;
            }
            default:
                break;
        }
        RefreshAllWindows(ctx);
        return;
    }

    CommitActiveEditField(ctx);

    auto toggle_dropdown = [&](GuiDropdownId id) {
        if (ctx->open_dropdown == id) {
            ctx->open_dropdown = GuiDropdownId::None;
        } else {
            ctx->open_dropdown = id;
            ctx->dropdown_anchor_rc = hit_rc;
        }
        RefreshAllWindows(ctx);
    };

    if (action == "DD_OPEN_ACERO_LAM")     { toggle_dropdown(GuiDropdownId::AceroLaminado); return; }
    if (action == "DD_OPEN_ACERO_CONF")    { toggle_dropdown(GuiDropdownId::AceroConformado); return; }
    if (action == "DD_OPEN_HORM_PERFIL")   { toggle_dropdown(GuiDropdownId::HormigonPerfil); return; }
    if (action == "DD_OPEN_HORM_PILARES")  { toggle_dropdown(GuiDropdownId::HormigonPilares); return; }
    if (action == "DD_OPEN_HORM_VIGAS")    { toggle_dropdown(GuiDropdownId::HormigonVigas); return; }
    if (action == "DD_OPEN_HORM_CIM")      { toggle_dropdown(GuiDropdownId::HormigonCimentacion); return; }
    if (action == "DD_OPEN_ACERO_BARRAS")  { toggle_dropdown(GuiDropdownId::AceroBarras); return; }
    if (action == "DD_OPEN_ARIDO")         { toggle_dropdown(GuiDropdownId::AridoHormigon); return; }
    if (action == "DD_OPEN_AMBIENTE")      { toggle_dropdown(GuiDropdownId::AmbienteVigas); return; }
    if (action == "DD_OPEN_NORMA_HORM")    { toggle_dropdown(GuiDropdownId::NormaHormigon); return; }
    if (action == "DD_OPEN_NORMA_LAM")     { toggle_dropdown(GuiDropdownId::NormaAceroLaminado); return; }
    if (action == "DD_OPEN_NORMA_CONF")    { toggle_dropdown(GuiDropdownId::NormaAceroConformado); return; }
    if (action == "DD_OPEN_NORMA_MAD")     { toggle_dropdown(GuiDropdownId::NormaMadera); return; }
    if (action == "DD_OPEN_NORMA_ALU")     { toggle_dropdown(GuiDropdownId::NormaAluminio); return; }
    if (action == "DD_OPEN_NORMA_SISMO")   { toggle_dropdown(GuiDropdownId::NormaSismo); return; }
    if (action == "DD_OPEN_MADERA_CLASE")  { toggle_dropdown(GuiDropdownId::MaderaClase); return; }
    if (action == "DD_OPEN_MADERA_SERV")   { toggle_dropdown(GuiDropdownId::MaderaServicio); return; }
    if (action == "DD_OPEN_ALU_ALEACION")  { toggle_dropdown(GuiDropdownId::AluminioAleacion); return; }
    if (action == "DD_OPEN_FUEGO_MIN")     { toggle_dropdown(GuiDropdownId::FuegoResistenciaMin); return; }
    if (action == "DD_OPEN_EL_NIEVE")      { toggle_dropdown(GuiDropdownId::EstadosLimiteNieve); return; }
    if (action == "DD_OPEN_BD_SERIE")      { toggle_dropdown(GuiDropdownId::BarraDescSerie); return; }
    if (action == "DD_OPEN_BD_PERFIL")     { toggle_dropdown(GuiDropdownId::BarraDescPerfil); return; }
    if (action == "DD_OPEN_BD_MAT")        { toggle_dropdown(GuiDropdownId::BarraDescMaterial); return; }
    if (action == "DD_OPEN_BD_DISP")       { toggle_dropdown(GuiDropdownId::BarraDescDisposicionCompuesta); return; }
    if (action == "DD_OPEN_CN_HIP")        { toggle_dropdown(GuiDropdownId::CargaNudoHipotesis); return; }
    if (action == "DD_OPEN_CB_HIP")        { toggle_dropdown(GuiDropdownId::CargaBarraHipotesis); return; }
    if (action == "DD_OPEN_CB_TIPO")       { toggle_dropdown(GuiDropdownId::CargaBarraTipo); return; }
    if (action == "DD_OPEN_CP_HIP")        { toggle_dropdown(GuiDropdownId::CargaPanyoHipotesis); return; }
    if (action == "DD_OPEN_CP_AMB")        { toggle_dropdown(GuiDropdownId::CargaPanyoAmbito); return; }
    if (action == "DD_OPEN_CP_MODO_LEY")   { toggle_dropdown(GuiDropdownId::CargaPanyoModoLey); return; }
    if (action == "DD_OPEN_CL_HIP")        { toggle_dropdown(GuiDropdownId::CargaLaminaHipotesis); return; }
    if (action == "DD_OPEN_CL_TIPO")       { toggle_dropdown(GuiDropdownId::CargaLaminaTipo); return; }
    if (action == "DD_OPEN_GP_TIP")        { toggle_dropdown(GuiDropdownId::GenPortTipologiaVano); return; }
    if (action == "DD_OPEN_GP_SERIE_COR")  { toggle_dropdown(GuiDropdownId::GenPortSerieCorreas); return; }
    if (action == "DD_OPEN_GP_ACERO_COR")  { toggle_dropdown(GuiDropdownId::GenPortAceroCorreas); return; }
    if (action == "DD_OPEN_GP_FIJ_COR")    { toggle_dropdown(GuiDropdownId::GenPortFijacionCorreas); return; }
    if (action == "DD_OPEN_GP_ZONA_NIEVE") { toggle_dropdown(GuiDropdownId::GenPortZonaNieve); return; }
    if (action == "DD_OPEN_GP_ZONA_VIENTO"){ toggle_dropdown(GuiDropdownId::GenPortZonaViento); return; }
    if (action == "DD_OPEN_GP_ASP_VIENTO") { toggle_dropdown(GuiDropdownId::GenPortAsperezaViento); return; }
    if (action == "DD_OPEN_RES3D_MAG_LAM") { toggle_dropdown(GuiDropdownId::Res3dMagnitudLamina); return; }
    if (action == "DD_OPEN_EXP_FORMATO")   { toggle_dropdown(GuiDropdownId::ExportFormatoFichero); return; }
    if (action == "DD_OPEN_UNI_DIAM")      { toggle_dropdown(GuiDropdownId::UnionDiametroTornillo); return; }
    if (action == "DD_OPEN_FUEGO_CLASE")   { toggle_dropdown(GuiDropdownId::FuegoClaseResistencia); return; }
    if (action == "DD_OPEN_FUEGO_REV")     { toggle_dropdown(GuiDropdownId::FuegoTipoRevestimiento); return; }

    if (action.rfind("RIBBON_SUBMENU:", 0) == 0) {
        app.toggle_ribbon_submenu(action.substr(15), hit_rc.x, hit_rc.bottom() + 2);
        RefreshAllWindows(ctx);
        return;
    }
    if (action.rfind("RIBBON_SUBITEM_", 0) == 0) {
        const std::size_t idx = static_cast<std::size_t>(std::stoul(action.substr(15)));
        app.execute_ribbon_submenu_item(idx);
        RefreshAllWindows(ctx);
        return;
    }

    ctx->open_dropdown = GuiDropdownId::None;

    // 2. Activación de campos de edición de texto / numéricos
    if (action == "EDIT_NO_DIR")   { BeginEditField(ctx, GuiEditField::NuevaObraDirectorio, app.dlg_nueva_obra().directorio()); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_NO_CLAVE") { BeginEditField(ctx, GuiEditField::NuevaObraClave, app.dlg_nueva_obra().nombre_fichero()); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_NO_DESC")  { BeginEditField(ctx, GuiEditField::NuevaObraDescripcion, app.dlg_nueva_obra().descripcion()); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_DG_DESC")  { BeginEditField(ctx, GuiEditField::DatosGenDescrObra, dg.descripcion); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_TERR_PERS"){ BeginEditField(ctx, GuiEditField::TerrenoPersistenteMpa, FormatDoubleCompact(dg.tension_terreno_persistente_mpa, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_TERR_ACC") { BeginEditField(ctx, GuiEditField::TerrenoAccidentalMpa, FormatDoubleCompact(dg.tension_terreno_accidental_mpa, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_PIL_ROZ")  { BeginEditField(ctx, GuiEditField::PiloteRozamientoFusteKpa, FormatDoubleCompact(dg.pilotes_hormigon.excentricidad_momento_minimo_m, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_PIL_FRAC") { BeginEditField(ctx, GuiEditField::PiloteFraccionDiametro, FormatDoubleCompact(dg.pilotes_hormigon.factor_pilotes_punta, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_PIL_LONG") { BeginEditField(ctx, GuiEditField::PiloteLongNoColabSupM, FormatDoubleCompact(dg.pilotes_hormigon.coeficiente_pandeo, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_MICRO_ADH"){ BeginEditField(ctx, GuiEditField::MicropiloteAdherenciaKpa, FormatDoubleCompact(dg.micropilotes.excentricidad_momento_minimo_m, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_MICRO_LONG"){ BeginEditField(ctx, GuiEditField::MicropiloteLongNoColabM, FormatDoubleCompact(dg.micropilotes.coeficiente_pandeo, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_DG_RECUB") { BeginEditField(ctx, GuiEditField::HormigonRecubrimientoCm, FormatDoubleCompact(dg.recubrimiento_geometrico_cm, 1)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_DG_MERMA") { BeginEditField(ctx, GuiEditField::HormigonMermaPct, FormatDoubleCompact(dg.merma_acero_pct, 1)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_SISMO_AG") { BeginEditField(ctx, GuiEditField::SismoAceleracionG, FormatDoubleCompact(dlg.config_sismo().aceleracion_basica_ag_g, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_SISMO_S")  { BeginEditField(ctx, GuiEditField::SismoFactorSueloS, FormatDoubleCompact(dlg.config_sismo().coeficiente_contribucion_k, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_SISMO_AMORT"){ BeginEditField(ctx, GuiEditField::SismoAmortiguamientoPct, FormatDoubleCompact(dlg.config_sismo().amortiguamiento_porcentaje, 1)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_SISMO_Q")  { BeginEditField(ctx, GuiEditField::SismoFactorQ, FormatDoubleCompact(dlg.config_sismo().factor_comportamiento_qx, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_FUEGO_TEMP"){ BeginEditField(ctx, GuiEditField::FuegoTempCriticaC, FormatDoubleCompact(dlg.config_fuego().temperatura_critica_acero_c, 0)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CAD_COTA_Z") { BeginEditField(ctx, GuiEditField::CadCotaTrabajoZ, FormatDoubleCompact(app.cota_trabajo_actual_m(), 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CAD_QUICK_XYZ") { BeginEditField(ctx, GuiEditField::CadQuickCoordExpr, app.drawing_state().coord_quick_expression); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CAD_MODAL_X") { BeginEditField(ctx, GuiEditField::CadModalCoordX, FormatDoubleCompact(app.drawing_state().coord_input_x_m, 3)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CAD_MODAL_Y") { BeginEditField(ctx, GuiEditField::CadModalCoordY, FormatDoubleCompact(app.drawing_state().coord_input_y_m, 3)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CAD_MODAL_Z") { BeginEditField(ctx, GuiEditField::CadModalCoordZ, FormatDoubleCompact(app.drawing_state().coord_input_z_m, 3)); RefreshAllWindows(ctx); return; }
    // Fase 14 (A-036): Activación de campos numéricos y controles de diálogos modales de Nudos y Barras
    if (action == "EDIT_NVE_KX")  { BeginEditField(ctx, GuiEditField::NudoVincExtKx, FormatDoubleCompact(app.dlg_vinc_ext_nudo().datos().kx_kn_m, 1)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_NVE_KY")  { BeginEditField(ctx, GuiEditField::NudoVincExtKy, FormatDoubleCompact(app.dlg_vinc_ext_nudo().datos().ky_kn_m, 1)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_NVE_KZ")  { BeginEditField(ctx, GuiEditField::NudoVincExtKz, FormatDoubleCompact(app.dlg_vinc_ext_nudo().datos().kz_kn_m, 1)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_NVE_KTX") { BeginEditField(ctx, GuiEditField::NudoVincExtKtx, FormatDoubleCompact(app.dlg_vinc_ext_nudo().datos().ktx_knm_rad, 1)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_NVE_KTY") { BeginEditField(ctx, GuiEditField::NudoVincExtKty, FormatDoubleCompact(app.dlg_vinc_ext_nudo().datos().kty_knm_rad, 1)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_NVE_KTZ") { BeginEditField(ctx, GuiEditField::NudoVincExtKtz, FormatDoubleCompact(app.dlg_vinc_ext_nudo().datos().ktz_knm_rad, 1)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_NVE_VX")  { BeginEditField(ctx, GuiEditField::NudoVincExtVecX, FormatDoubleCompact(app.dlg_vinc_ext_nudo().datos().vector_direccion_o_normal.x, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_NVE_VY")  { BeginEditField(ctx, GuiEditField::NudoVincExtVecY, FormatDoubleCompact(app.dlg_vinc_ext_nudo().datos().vector_direccion_o_normal.y, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_NVE_VZ")  { BeginEditField(ctx, GuiEditField::NudoVincExtVecZ, FormatDoubleCompact(app.dlg_vinc_ext_nudo().datos().vector_direccion_o_normal.z, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_NVE_DX")  { BeginEditField(ctx, GuiEditField::NudoVincExtDespX, FormatDoubleCompact(app.dlg_vinc_ext_nudo().datos().desp_prescrito_m.x, 4)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_NVE_DY")  { BeginEditField(ctx, GuiEditField::NudoVincExtDespY, FormatDoubleCompact(app.dlg_vinc_ext_nudo().datos().desp_prescrito_m.y, 4)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_NVE_DZ")  { BeginEditField(ctx, GuiEditField::NudoVincExtDespZ, FormatDoubleCompact(app.dlg_vinc_ext_nudo().datos().desp_prescrito_m.z, 4)); RefreshAllWindows(ctx); return; }
    if (action.rfind("NVE_TIPO_", 0) == 0) {
        const int tidx = std::stoi(action.substr(9));
        if (tidx >= 0 && tidx < 12) {
            app.dlg_vinc_ext_nudo().set_tipo(static_cast<model::VinculacionExterior>(tidx));
        }
        RefreshAllWindows(ctx);
        return;
    }
    if (action.rfind("NVE_GDL_", 0) == 0) {
        const int gidx = std::stoi(action.substr(8));
        if (gidx >= 0 && gidx < 6) {
            app.dlg_vinc_ext_nudo().datos_mut().gdl_coaccionados[gidx] = !app.dlg_vinc_ext_nudo().datos().gdl_coaccionados[gidx];
            app.dlg_vinc_ext_nudo().set_tipo(model::VinculacionExterior::CoaccionGenericaPorGDL);
        }
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "NVE_TOGGLE_GIROS") {
        app.dlg_vinc_ext_nudo().datos_mut().giros_coaccionados = !app.dlg_vinc_ext_nudo().datos().giros_coaccionados;
        app.dlg_vinc_ext_nudo().set_tipo(app.dlg_vinc_ext_nudo().tipo());
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "NVE_TOGGLE_COMP") {
        app.dlg_vinc_ext_nudo().set_tipo(model::VinculacionExterior::ApoyoNoLinealSoloCompresion);
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "NVE_TOGGLE_TRAC") {
        app.dlg_vinc_ext_nudo().set_tipo(model::VinculacionExterior::ApoyoNoLinealSoloTraccion);
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "NVI_TIPO_EMP")  { app.dlg_vinc_int_nudo().set_tipo(model::TipoVinculacionInterior::Empotrado); RefreshAllWindows(ctx); return; }
    if (action == "NVI_TIPO_ART")  { app.dlg_vinc_int_nudo().set_tipo(model::TipoVinculacionInterior::Articulado); RefreshAllWindows(ctx); return; }
    if (action == "NVI_TIPO_PARC") { app.dlg_vinc_int_nudo().set_tipo(model::TipoVinculacionInterior::ParcialmenteEmpotrado); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_NVI_ALPHA"){ BeginEditField(ctx, GuiEditField::NudoVincIntAlpha, FormatDoubleCompact(app.dlg_vinc_int_nudo().grado_empotramiento(), 3)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_NVI_RADIO"){ BeginEditField(ctx, GuiEditField::NudoVincIntRadio, FormatDoubleCompact(app.dlg_vinc_int_nudo().radio_dimension_finita_m(), 3)); RefreshAllWindows(ctx); return; }

    if (action == "BD_FAM_LAM")  { app.dlg_describir_barra().seleccionar_familia(app.obra(), model::FamiliaMaterialPerfil::AceroLaminado); RefreshAllWindows(ctx); return; }
    if (action == "BD_FAM_CONF") { app.dlg_describir_barra().seleccionar_familia(app.obra(), model::FamiliaMaterialPerfil::AceroConformado); RefreshAllWindows(ctx); return; }
    if (action == "BD_FAM_MAD")  { app.dlg_describir_barra().seleccionar_familia(app.obra(), model::FamiliaMaterialPerfil::Madera); RefreshAllWindows(ctx); return; }
    if (action == "BD_FAM_ALU")  { app.dlg_describir_barra().seleccionar_familia(app.obra(), model::FamiliaMaterialPerfil::Aluminio); RefreshAllWindows(ctx); return; }
    if (action == "BD_FAM_HORM") { app.dlg_describir_barra().seleccionar_familia(app.obra(), model::FamiliaMaterialPerfil::Hormigon); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BD_SEP_MM")   { BeginEditField(ctx, GuiEditField::BarraDescSepPerfilesMm, FormatDoubleCompact(app.dlg_describir_barra().separacion_perfiles_mm(), 1)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BD_SEP_PRES") { BeginEditField(ctx, GuiEditField::BarraDescSepPresillasM, FormatDoubleCompact(app.dlg_describir_barra().separacion_presillas_m(), 2)); RefreshAllWindows(ctx); return; }
    if (action == "BD_TOGGLE_TIRANTE")   { app.dlg_describir_barra().set_es_tirante(!app.dlg_describir_barra().es_tirante()); RefreshAllWindows(ctx); return; }
    if (action == "BD_TOGGLE_SOLO_COMP") { app.dlg_describir_barra().set_solo_compresion(!app.dlg_describir_barra().solo_compresion()); RefreshAllWindows(ctx); return; }
    if (action == "BD_TOGGLE_CART_INI")  { app.dlg_describir_barra().cartelas_mut().activa_ini = !app.dlg_describir_barra().cartelas().activa_ini; RefreshAllWindows(ctx); return; }
    if (action == "BD_TOGGLE_CART_FIN")  { app.dlg_describir_barra().cartelas_mut().activa_fin = !app.dlg_describir_barra().cartelas().activa_fin; RefreshAllWindows(ctx); return; }
    if (action == "BD_TOGGLE_CART_DOBLE"){ app.dlg_describir_barra().cartelas_mut().doble_cartela_sup_inf = !app.dlg_describir_barra().cartelas().doble_cartela_sup_inf; RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BD_CL_INI") { BeginEditField(ctx, GuiEditField::BarraDescCartelaLongIniM, FormatDoubleCompact(app.dlg_describir_barra().cartelas().longitud_ini_m, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BD_CH_INI") { BeginEditField(ctx, GuiEditField::BarraDescCartelaCantoIniMm, FormatDoubleCompact(app.dlg_describir_barra().cartelas().canto_adicional_ini_mm, 0)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BD_CL_FIN") { BeginEditField(ctx, GuiEditField::BarraDescCartelaLongFinM, FormatDoubleCompact(app.dlg_describir_barra().cartelas().longitud_fin_m, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BD_CH_FIN") { BeginEditField(ctx, GuiEditField::BarraDescCartelaCantoFinMm, FormatDoubleCompact(app.dlg_describir_barra().cartelas().canto_adicional_fin_mm, 0)); RefreshAllWindows(ctx); return; }

    if (action == "EDIT_BDISP_ANG")    { BeginEditField(ctx, GuiEditField::BarraDispAnguloDeg, FormatDoubleCompact(app.dlg_disposicion_barra().angulo_giro_deg(), 2)); RefreshAllWindows(ctx); return; }
    if (action == "BDISP_ANG_0")       { app.dlg_disposicion_barra().set_angulo_giro_deg(0.0); RefreshAllWindows(ctx); return; }
    if (action == "BDISP_ANG_90")      { app.dlg_disposicion_barra().set_angulo_giro_deg(90.0); RefreshAllWindows(ctx); return; }
    if (action == "BDISP_ANG_180")     { app.dlg_disposicion_barra().set_angulo_giro_deg(180.0); RefreshAllWindows(ctx); return; }
    if (action.rfind("BDISP_PT_", 0) == 0) {
        const int pidx = std::stoi(action.substr(9));
        if (pidx >= 0 && pidx <= 9) {
            app.dlg_disposicion_barra().set_punto_ajuste(static_cast<model::PuntoAjusteSeccion>(pidx));
        }
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "EDIT_BDISP_DY_INI") { BeginEditField(ctx, GuiEditField::BarraDispDespYIniM, FormatDoubleCompact(app.dlg_disposicion_barra().disposicion().desp_y_ini_m, 3)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BDISP_DZ_INI") { BeginEditField(ctx, GuiEditField::BarraDispDespZIniM, FormatDoubleCompact(app.dlg_disposicion_barra().disposicion().desp_z_ini_m, 3)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BDISP_DY_FIN") { BeginEditField(ctx, GuiEditField::BarraDispDespYFinM, FormatDoubleCompact(app.dlg_disposicion_barra().disposicion().desp_y_fin_m, 3)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BDISP_DZ_FIN") { BeginEditField(ctx, GuiEditField::BarraDispDespZFinM, FormatDoubleCompact(app.dlg_disposicion_barra().disposicion().desp_z_fin_m, 3)); RefreshAllWindows(ctx); return; }

    if (action == "BPAN_XY_NONE") { app.dlg_pandeo_barra().datos_mut().modo_xy = model::ModoCalculoPandeo::SinPandeo; app.dlg_pandeo_barra().datos_mut().beta_xy = 0.0; RefreshAllWindows(ctx); return; }
    if (action == "BPAN_XY_BETA") { app.dlg_pandeo_barra().datos_mut().modo_xy = model::ModoCalculoPandeo::CoeficienteBetaUsuario; RefreshAllWindows(ctx); return; }
    if (action == "BPAN_XY_LK")   { app.dlg_pandeo_barra().datos_mut().modo_xy = model::ModoCalculoPandeo::LongitudEfectivaLkUsuario; RefreshAllWindows(ctx); return; }
    if (action == "BPAN_XZ_NONE") { app.dlg_pandeo_barra().datos_mut().modo_xz = model::ModoCalculoPandeo::SinPandeo; app.dlg_pandeo_barra().datos_mut().beta_xz = 0.0; RefreshAllWindows(ctx); return; }
    if (action == "BPAN_XZ_BETA") { app.dlg_pandeo_barra().datos_mut().modo_xz = model::ModoCalculoPandeo::CoeficienteBetaUsuario; RefreshAllWindows(ctx); return; }
    if (action == "BPAN_XZ_LK")   { app.dlg_pandeo_barra().datos_mut().modo_xz = model::ModoCalculoPandeo::LongitudEfectivaLkUsuario; RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BPAN_BXY")  { BeginEditField(ctx, GuiEditField::BarraPandeoBetaXY, FormatDoubleCompact(app.dlg_pandeo_barra().datos().beta_xy, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BPAN_BXZ")  { BeginEditField(ctx, GuiEditField::BarraPandeoBetaXZ, FormatDoubleCompact(app.dlg_pandeo_barra().datos().beta_xz, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BPAN_LKXY") { BeginEditField(ctx, GuiEditField::BarraPandeoLkXY, FormatDoubleCompact(app.dlg_pandeo_barra().datos().lk_xy_m, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BPAN_LKXZ") { BeginEditField(ctx, GuiEditField::BarraPandeoLkXZ, FormatDoubleCompact(app.dlg_pandeo_barra().datos().lk_xz_m, 2)); RefreshAllWindows(ctx); return; }
    if (action == "BPAN_AUTO_INTRASL") { app.dlg_pandeo_barra().calcular_automatico(app.obra_mut(), false, false); RefreshAllWindows(ctx); return; }
    if (action == "BPAN_AUTO_TRASL")   { app.dlg_pandeo_barra().calcular_automatico(app.obra_mut(), true, true); RefreshAllWindows(ctx); return; }

    if (action == "BPL_TOGGLE_SUP")     { app.dlg_pandeo_lateral_barra().datos_mut().comprobar_ala_superior = !app.dlg_pandeo_lateral_barra().datos().comprobar_ala_superior; RefreshAllWindows(ctx); return; }
    if (action == "BPL_TOGGLE_INF")     { app.dlg_pandeo_lateral_barra().datos_mut().comprobar_ala_inferior = !app.dlg_pandeo_lateral_barra().datos().comprobar_ala_inferior; RefreshAllWindows(ctx); return; }
    if (action == "BPL_TOGGLE_C1_AUTO") { app.dlg_pandeo_lateral_barra().datos_mut().calcular_c1_automatico = !app.dlg_pandeo_lateral_barra().datos().calcular_c1_automatico; RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BPL_BSUP")  { BeginEditField(ctx, GuiEditField::BarraPanLatBetaSup, FormatDoubleCompact(app.dlg_pandeo_lateral_barra().datos().beta_lt_ala_sup, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BPL_BINF")  { BeginEditField(ctx, GuiEditField::BarraPanLatBetaInf, FormatDoubleCompact(app.dlg_pandeo_lateral_barra().datos().beta_lt_ala_inf, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BPL_LCSUP") { BeginEditField(ctx, GuiEditField::BarraPanLatLcSup, FormatDoubleCompact(app.dlg_pandeo_lateral_barra().datos().lc_ala_sup_m, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BPL_LCINF") { BeginEditField(ctx, GuiEditField::BarraPanLatLcInf, FormatDoubleCompact(app.dlg_pandeo_lateral_barra().datos().lc_ala_inf_m, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BPL_C1")    { BeginEditField(ctx, GuiEditField::BarraPanLatC1, FormatDoubleCompact(app.dlg_pandeo_lateral_barra().datos().coeficiente_c1, 2)); RefreshAllWindows(ctx); return; }

    if (action == "BFL_MED_SEC")  { app.dlg_flecha_barra().datos_mut().tipo_medicion = model::TipoMedicionFlecha::SecanteEntreExtremos; RefreshAllWindows(ctx); return; }
    if (action == "BFL_MED_TINI") { app.dlg_flecha_barra().datos_mut().tipo_medicion = model::TipoMedicionFlecha::TangenteExtremoInicial; RefreshAllWindows(ctx); return; }
    if (action == "BFL_MED_TFIN") { app.dlg_flecha_barra().datos_mut().tipo_medicion = model::TipoMedicionFlecha::TangenteExtremoFinal; RefreshAllWindows(ctx); return; }
    if (action == "BFL_TOGGLE_INST") { app.dlg_flecha_barra().datos_mut().flecha_instantanea_sobrecarga.activa = !app.dlg_flecha_barra().datos().flecha_instantanea_sobrecarga.activa; RefreshAllWindows(ctx); return; }
    if (action == "BFL_TOGGLE_ACT")  { app.dlg_flecha_barra().datos_mut().flecha_activa.activa = !app.dlg_flecha_barra().datos().flecha_activa.activa; RefreshAllWindows(ctx); return; }
    if (action == "BFL_TOGGLE_TOT")  { app.dlg_flecha_barra().datos_mut().flecha_total_plazo_infinito.activa = !app.dlg_flecha_barra().datos().flecha_total_plazo_infinito.activa; RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BFL_INST_LN")  { BeginEditField(ctx, GuiEditField::BarraFlechaInstLN, FormatDoubleCompact(app.dlg_flecha_barra().datos().flecha_instantanea_sobrecarga.divisor_relativo_l_n, 0)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BFL_INST_ABS") { BeginEditField(ctx, GuiEditField::BarraFlechaInstAbsMm, FormatDoubleCompact(app.dlg_flecha_barra().datos().flecha_instantanea_sobrecarga.limite_absoluto_mm, 1)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BFL_ACT_LN")   { BeginEditField(ctx, GuiEditField::BarraFlechaActivaLN, FormatDoubleCompact(app.dlg_flecha_barra().datos().flecha_activa.divisor_relativo_l_n, 0)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BFL_ACT_ABS")  { BeginEditField(ctx, GuiEditField::BarraFlechaActivaAbsMm, FormatDoubleCompact(app.dlg_flecha_barra().datos().flecha_activa.limite_absoluto_mm, 1)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BFL_TOT_LN")   { BeginEditField(ctx, GuiEditField::BarraFlechaTotalLN, FormatDoubleCompact(app.dlg_flecha_barra().datos().flecha_total_plazo_infinito.divisor_relativo_l_n, 0)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BFL_TOT_ABS")  { BeginEditField(ctx, GuiEditField::BarraFlechaTotalAbsMm, FormatDoubleCompact(app.dlg_flecha_barra().datos().flecha_total_plazo_infinito.limite_absoluto_mm, 1)); RefreshAllWindows(ctx); return; }
    if (action == "BFL_PRESET_300" || action == "BFL_PRESET_400" || action == "BFL_PRESET_500") {
        const double div = (action == "BFL_PRESET_300") ? 300.0 : ((action == "BFL_PRESET_400") ? 400.0 : 500.0);
        app.dlg_flecha_barra().datos_mut().flecha_instantanea_sobrecarga.divisor_relativo_l_n = div;
        app.dlg_flecha_barra().datos_mut().flecha_activa.divisor_relativo_l_n = div;
        app.dlg_flecha_barra().datos_mut().flecha_total_plazo_infinito.divisor_relativo_l_n = div;
        RefreshAllWindows(ctx);
        return;
    }

    if (action == "EDIT_BEM_XY_INI") { BeginEditField(ctx, GuiEditField::BarraEmpXYIni, FormatDoubleCompact(app.dlg_empotramiento_barra().datos().emp_xy_ini, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BEM_XY_FIN") { BeginEditField(ctx, GuiEditField::BarraEmpXYFin, FormatDoubleCompact(app.dlg_empotramiento_barra().datos().emp_xy_fin, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BEM_XZ_INI") { BeginEditField(ctx, GuiEditField::BarraEmpXZIni, FormatDoubleCompact(app.dlg_empotramiento_barra().datos().emp_xz_ini, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BEM_XZ_FIN") { BeginEditField(ctx, GuiEditField::BarraEmpXZFin, FormatDoubleCompact(app.dlg_empotramiento_barra().datos().emp_xz_fin, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BEM_T_INI")  { BeginEditField(ctx, GuiEditField::BarraEmpTorsionIni, FormatDoubleCompact(app.dlg_empotramiento_barra().datos().emp_torsion_ini, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BEM_T_FIN")  { BeginEditField(ctx, GuiEditField::BarraEmpTorsionFin, FormatDoubleCompact(app.dlg_empotramiento_barra().datos().emp_torsion_fin, 2)); RefreshAllWindows(ctx); return; }
    if (action == "BEM_ART_INI")     { app.dlg_empotramiento_barra().articular_extremo_inicial(); RefreshAllWindows(ctx); return; }
    if (action == "BEM_ART_FIN")     { app.dlg_empotramiento_barra().articular_extremo_final(); RefreshAllWindows(ctx); return; }
    if (action == "BEM_EMP_ALL")     { app.dlg_empotramiento_barra().empotrar_ambos_extremos(); RefreshAllWindows(ctx); return; }
    if (action == "BEM_TOGGLE_KR_INI"){ app.dlg_empotramiento_barra().datos_mut().usar_rigidez_rotacional_ini = !app.dlg_empotramiento_barra().datos().usar_rigidez_rotacional_ini; RefreshAllWindows(ctx); return; }
    if (action == "BEM_TOGGLE_KR_FIN"){ app.dlg_empotramiento_barra().datos_mut().usar_rigidez_rotacional_fin = !app.dlg_empotramiento_barra().datos().usar_rigidez_rotacional_fin; RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BEM_KRXY_INI"){ BeginEditField(ctx, GuiEditField::BarraKrotXYIni, FormatDoubleCompact(app.dlg_empotramiento_barra().datos().k_rot_xy_ini_knm_rad, 1)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BEM_KRXY_FIN"){ BeginEditField(ctx, GuiEditField::BarraKrotXYFin, FormatDoubleCompact(app.dlg_empotramiento_barra().datos().k_rot_xy_fin_knm_rad, 1)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BEM_KRXZ_INI"){ BeginEditField(ctx, GuiEditField::BarraKrotXZIni, FormatDoubleCompact(app.dlg_empotramiento_barra().datos().k_rot_xz_ini_knm_rad, 1)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_BEM_KRXZ_FIN"){ BeginEditField(ctx, GuiEditField::BarraKrotXZFin, FormatDoubleCompact(app.dlg_empotramiento_barra().datos().k_rot_xz_fin_knm_rad, 1)); RefreshAllWindows(ctx); return; }

    // Fase 14 (A-037): Acciones y campos numéricos de los 4 diálogos modales de Cargas
    if (action == "EDIT_CN_FX") { BeginEditField(ctx, GuiEditField::CargaNudoFx, FormatDoubleCompact(app.dlg_carga_nudo().fuerzas_kn().x, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CN_FY") { BeginEditField(ctx, GuiEditField::CargaNudoFy, FormatDoubleCompact(app.dlg_carga_nudo().fuerzas_kn().y, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CN_FZ") { BeginEditField(ctx, GuiEditField::CargaNudoFz, FormatDoubleCompact(app.dlg_carga_nudo().fuerzas_kn().z, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CN_MX") { BeginEditField(ctx, GuiEditField::CargaNudoMx, FormatDoubleCompact(app.dlg_carga_nudo().momentos_knm().x, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CN_MY") { BeginEditField(ctx, GuiEditField::CargaNudoMy, FormatDoubleCompact(app.dlg_carga_nudo().momentos_knm().y, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CN_MZ") { BeginEditField(ctx, GuiEditField::CargaNudoMz, FormatDoubleCompact(app.dlg_carga_nudo().momentos_knm().z, 2)); RefreshAllWindows(ctx); return; }
    if (action == "CN_TOGGLE_DESP") { app.dlg_carga_nudo().set_tiene_desplazamiento_prescrito(!app.dlg_carga_nudo().tiene_desplazamiento_prescrito()); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CN_DX") { BeginEditField(ctx, GuiEditField::CargaNudoDespX, FormatDoubleCompact(app.dlg_carga_nudo().desp_prescrito_m().x, 4)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CN_DY") { BeginEditField(ctx, GuiEditField::CargaNudoDespY, FormatDoubleCompact(app.dlg_carga_nudo().desp_prescrito_m().y, 4)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CN_DZ") { BeginEditField(ctx, GuiEditField::CargaNudoDespZ, FormatDoubleCompact(app.dlg_carga_nudo().desp_prescrito_m().z, 4)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CN_GX") { BeginEditField(ctx, GuiEditField::CargaNudoGiroX, FormatDoubleCompact(app.dlg_carga_nudo().giro_prescrito_rad().x, 4)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CN_GY") { BeginEditField(ctx, GuiEditField::CargaNudoGiroY, FormatDoubleCompact(app.dlg_carga_nudo().giro_prescrito_rad().y, 4)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CN_GZ") { BeginEditField(ctx, GuiEditField::CargaNudoGiroZ, FormatDoubleCompact(app.dlg_carga_nudo().giro_prescrito_rad().z, 4)); RefreshAllWindows(ctx); return; }

    if (action == "EDIT_CB_QINI") { BeginEditField(ctx, GuiEditField::CargaBarraQIni, FormatDoubleCompact(app.dlg_carga_barra().q_ini_kn_m(), 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CB_QFIN") { BeginEditField(ctx, GuiEditField::CargaBarraQFin, FormatDoubleCompact(app.dlg_carga_barra().q_fin_kn_m(), 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CB_XINI") { BeginEditField(ctx, GuiEditField::CargaBarraXIni, FormatDoubleCompact(app.dlg_carga_barra().x_ini_rel(), 3)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CB_XFIN") { BeginEditField(ctx, GuiEditField::CargaBarraXFin, FormatDoubleCompact(app.dlg_carga_barra().x_fin_rel(), 3)); RefreshAllWindows(ctx); return; }
    if (action == "CB_EJES_GEN")  { app.dlg_carga_barra().set_sistema_ejes(model::SistemaEjesCarga::Generales); RefreshAllWindows(ctx); return; }
    if (action == "CB_EJES_LOC")  { app.dlg_carga_barra().set_sistema_ejes(model::SistemaEjesCarga::LocalesElemento); RefreshAllWindows(ctx); return; }
    if (action == "CB_EJES_PROY") { app.dlg_carga_barra().set_sistema_ejes(model::SistemaEjesCarga::ProyeccionPlanta); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CB_UX")   { BeginEditField(ctx, GuiEditField::CargaBarraDirX, FormatDoubleCompact(app.dlg_carga_barra().direccion().x, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CB_UY")   { BeginEditField(ctx, GuiEditField::CargaBarraDirY, FormatDoubleCompact(app.dlg_carga_barra().direccion().y, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CB_UZ")   { BeginEditField(ctx, GuiEditField::CargaBarraDirZ, FormatDoubleCompact(app.dlg_carga_barra().direccion().z, 2)); RefreshAllWindows(ctx); return; }
    if (action == "CB_DIR_NEG_Z") { app.dlg_carga_barra().set_direccion({0.0, 0.0, -1.0}); RefreshAllWindows(ctx); return; }
    if (action == "CB_DIR_POS_X") { app.dlg_carga_barra().set_direccion({1.0, 0.0, 0.0}); RefreshAllWindows(ctx); return; }
    if (action == "CB_DIR_POS_Y") { app.dlg_carga_barra().set_direccion({0.0, 1.0, 0.0}); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CB_DTU")  { BeginEditField(ctx, GuiEditField::CargaBarraDTUnif, FormatDoubleCompact(app.dlg_carga_barra().delta_temp_uniforme_c(), 1)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CB_DTG")  { BeginEditField(ctx, GuiEditField::CargaBarraDTGrad, FormatDoubleCompact(app.dlg_carga_barra().delta_temp_gradiente_c(), 1)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CB_NP")   { BeginEditField(ctx, GuiEditField::CargaBarraPretNp, FormatDoubleCompact(app.dlg_carga_barra().axil_pretensado_kn(), 1)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CB_EP")   { BeginEditField(ctx, GuiEditField::CargaBarraPretEp, FormatDoubleCompact(app.dlg_carga_barra().excentricidad_pretensado_m(), 3)); RefreshAllWindows(ctx); return; }

    if (action == "EDIT_CP_Q1")   { BeginEditField(ctx, GuiEditField::CargaPanyoValorQ, FormatDoubleCompact(app.dlg_carga_superficial_panyo().valor_kn_m2(), 2)); RefreshAllWindows(ctx); return; }
    if (action == "CP_TOGGLE_VAR"){ app.dlg_carga_superficial_panyo().set_es_variable(!app.dlg_carga_superficial_panyo().es_variable()); RefreshAllWindows(ctx); return; }
    if (action == "CP_TOGGLE_APPLY_LOAD") { app.dlg_carga_superficial_panyo().set_aplicar_carga_al_aceptar(!app.dlg_carga_superficial_panyo().aplicar_carga_al_aceptar()); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CP_Q2")   { BeginEditField(ctx, GuiEditField::CargaPanyoValorQ2, FormatDoubleCompact(app.dlg_carga_superficial_panyo().valor_q2_kn_m2(), 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CP_Q3")   { BeginEditField(ctx, GuiEditField::CargaPanyoValorQ3, FormatDoubleCompact(app.dlg_carga_superficial_panyo().valor_q3_kn_m2(), 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CP_COEF_A") { BeginEditField(ctx, GuiEditField::CargaPanyoCoefLinealA, FormatDoubleCompact(app.dlg_carga_superficial_panyo().carga().coef_lineal_a, 3)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CP_COEF_B") { BeginEditField(ctx, GuiEditField::CargaPanyoCoefLinealB, FormatDoubleCompact(app.dlg_carga_superficial_panyo().carga().coef_lineal_b, 3)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CP_BAND_IZQ") { BeginEditField(ctx, GuiEditField::CargaPanyoAnchoBandaIzq, FormatDoubleCompact(app.dlg_carga_superficial_panyo().carga().ancho_banda_izq_m, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CP_BAND_DER") { BeginEditField(ctx, GuiEditField::CargaPanyoAnchoBandaDer, FormatDoubleCompact(app.dlg_carga_superficial_panyo().carga().ancho_banda_der_m, 2)); RefreshAllWindows(ctx); return; }
    if (action == "CP_EJES_GEN")  { app.dlg_carga_superficial_panyo().set_en_ejes_locales_panyo(false); RefreshAllWindows(ctx); return; }
    if (action == "CP_EJES_LOC")  { app.dlg_carga_superficial_panyo().set_en_ejes_locales_panyo(true); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CP_UX")   { BeginEditField(ctx, GuiEditField::CargaPanyoDirX, FormatDoubleCompact(app.dlg_carga_superficial_panyo().direccion().x, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CP_UY")   { BeginEditField(ctx, GuiEditField::CargaPanyoDirY, FormatDoubleCompact(app.dlg_carga_superficial_panyo().direccion().y, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CP_UZ")   { BeginEditField(ctx, GuiEditField::CargaPanyoDirZ, FormatDoubleCompact(app.dlg_carga_superficial_panyo().direccion().z, 2)); RefreshAllWindows(ctx); return; }
    if (action == "CP_DIR_NEG_Z") { app.dlg_carga_superficial_panyo().set_direccion({0.0, 0.0, -1.0}); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CP_REF")  { BeginEditField(ctx, GuiEditField::CargaPanyoReferencia, app.dlg_carga_superficial_panyo().referencia_panyo()); RefreshAllWindows(ctx); return; }
    if (action == "CP_REP_UNI")   { app.dlg_carga_superficial_panyo().set_tipo_reparto_panyo(model::TipoRepartoPanyo::Unidireccional); RefreshAllWindows(ctx); return; }
    if (action == "CP_REP_BIDIR") { app.dlg_carga_superficial_panyo().set_tipo_reparto_panyo(model::TipoRepartoPanyo::BidireccionalIsotropo); RefreshAllWindows(ctx); return; }
    if (action == "CP_DIR_ARISTA_0") { app.dlg_carga_superficial_panyo().seleccionar_direccion_reparto_por_arista(app.obra(), 0); RefreshAllWindows(ctx); return; }
    if (action == "CP_DIR_ARISTA_1") { app.dlg_carga_superficial_panyo().seleccionar_direccion_reparto_por_arista(app.obra(), 1); RefreshAllWindows(ctx); return; }
    if (action.rfind("CP_TOG_BAR_", 0) == 0) {
        const std::uint32_t bid = static_cast<std::uint32_t>(std::stoul(action.substr(11)));
        app.dlg_carga_superficial_panyo().toggle_barra_excluida(bid);
        RefreshAllWindows(ctx);
        return;
    }

    if (action == "EDIT_CL_Q")    { BeginEditField(ctx, GuiEditField::CargaLaminaValorQ, FormatDoubleCompact(app.dlg_carga_lamina().valor_kn_m2_o_kn(), 2)); RefreshAllWindows(ctx); return; }
    if (action == "CL_EJES_GEN")  { app.dlg_carga_lamina().set_sistema_ejes(model::SistemaEjesCarga::Generales); RefreshAllWindows(ctx); return; }
    if (action == "CL_EJES_LOC")  { app.dlg_carga_lamina().set_sistema_ejes(model::SistemaEjesCarga::LocalesElemento); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CL_UX")   { BeginEditField(ctx, GuiEditField::CargaLaminaDirX, FormatDoubleCompact(app.dlg_carga_lamina().direccion().x, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CL_UY")   { BeginEditField(ctx, GuiEditField::CargaLaminaDirY, FormatDoubleCompact(app.dlg_carga_lamina().direccion().y, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CL_UZ")   { BeginEditField(ctx, GuiEditField::CargaLaminaDirZ, FormatDoubleCompact(app.dlg_carga_lamina().direccion().z, 2)); RefreshAllWindows(ctx); return; }
    if (action == "CL_DIR_NEG_Z") { app.dlg_carga_lamina().set_direccion({0.0, 0.0, -1.0}); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CL_DTU")  { BeginEditField(ctx, GuiEditField::CargaLaminaDTUnif, FormatDoubleCompact(app.dlg_carga_lamina().delta_temp_uniforme_c(), 1)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CL_DTG")  { BeginEditField(ctx, GuiEditField::CargaLaminaDTGrad, FormatDoubleCompact(app.dlg_carga_lamina().delta_temp_gradiente_c(), 1)); RefreshAllWindows(ctx); return; }

    // Fase 14 (A-038): Acciones y campos del Generador de Pórticos e Importación DXF/TXT/IFC
    if (action == "EDIT_WIZ_IMP_PATH")   { BeginEditField(ctx, GuiEditField::WizardImportPath, app.wizard_nueva_obra().ruta_fichero_importacion()); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_WIZ_IMP_PERFIL") { BeginEditField(ctx, GuiEditField::WizardImportPerfil, app.wizard_nueva_obra().perfil_importacion_defecto()); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_WIZ_IMP_MAT")    { BeginEditField(ctx, GuiEditField::WizardImportMaterial, app.wizard_nueva_obra().material_importacion_defecto()); RefreshAllWindows(ctx); return; }
    if (action == "WIZ_OPEN_GENPORT_DIALOG") {
        app.open_generador_porticos_dialog();
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "WIZ_OPEN_IMPORT_DIALOG") {
        app.open_importacion_dxf_ifc_dialog(app.wizard_nueva_obra().modo_seleccionado());
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "BTN_WIZ_BROWSE_IMPORT") {
        wchar_t file_buf[MAX_PATH] = L"";
        OPENFILENAMEW ofn{};
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = ctx->hwnd_main;
        const bool is_ifc = (app.wizard_nueva_obra().modo_seleccionado() == ModoCreacionNuevaObra::IntroduccionAutomaticaIFC);
        ofn.lpstrFilter = is_ifc
            ? L"Modelos BIM IFC (*.ifc)\0*.ifc\0Todos los ficheros (*.*)\0*.*\0"
            : L"Ficheros DXF y Texto (*.dxf;*.txt)\0*.dxf;*.txt\0Ficheros AutoCAD DXF (*.dxf)\0*.dxf\0Ficheros de Texto (*.txt)\0*.txt\0Todos los ficheros (*.*)\0*.*\0";
        ofn.lpstrFile = file_buf;
        ofn.nMaxFile = MAX_PATH;
        ofn.lpstrDefExt = is_ifc ? L"ifc" : L"dxf";
        ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
        if (GetOpenFileNameW(&ofn)) {
            const std::filesystem::path p(file_buf);
            app.wizard_nueva_obra().set_ruta_fichero_importacion(p.string());
        }
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "EDIT_GP_NUM_PORT") { BeginEditField(ctx, GuiEditField::GenPortNumPorticos, std::to_string(app.dlg_generador_porticos().numero_porticos())); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_GP_SEP_M")    { BeginEditField(ctx, GuiEditField::GenPortSeparacionM, FormatDoubleCompact(app.dlg_generador_porticos().separacion_porticos_m(), 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_GP_LUZ")      { BeginEditField(ctx, GuiEditField::GenPortVanoLuzM, FormatDoubleCompact(app.dlg_generador_porticos().vano_activo().luz_m, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_GP_H1")       { BeginEditField(ctx, GuiEditField::GenPortVanoH1M, FormatDoubleCompact(app.dlg_generador_porticos().vano_activo().altura_pilar_izq_m, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_GP_H2")       { BeginEditField(ctx, GuiEditField::GenPortVanoH2M, FormatDoubleCompact(app.dlg_generador_porticos().vano_activo().altura_pilar_der_m, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_GP_HC")       { BeginEditField(ctx, GuiEditField::GenPortVanoHcM, FormatDoubleCompact(app.dlg_generador_porticos().vano_activo().altura_cumbrera_m, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_GP_PESO_CUB") { BeginEditField(ctx, GuiEditField::GenPortPesoCubierta, FormatDoubleCompact(app.dlg_generador_porticos().peso_cerramiento_cubierta_kn_m2(), 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_GP_PESO_FACH"){ BeginEditField(ctx, GuiEditField::GenPortPesoFachada, FormatDoubleCompact(app.dlg_generador_porticos().peso_cerramiento_fachada_kn_m2(), 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_GP_SC_CUB")   { BeginEditField(ctx, GuiEditField::GenPortSobrecargaCubierta, FormatDoubleCompact(app.dlg_generador_porticos().sobrecarga_uso_cubierta_kn_m2(), 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_GP_SEP_COR")  { BeginEditField(ctx, GuiEditField::GenPortSeparacionCorreasM, FormatDoubleCompact(app.dlg_generador_porticos().separacion_correas_m(), 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_GP_ALT_NIEVE"){ BeginEditField(ctx, GuiEditField::GenPortAltitudNieveM, FormatDoubleCompact(app.dlg_generador_porticos().altitud_nieve_m(), 0)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_GP_CE_NIEVE") { BeginEditField(ctx, GuiEditField::GenPortCoefExposicionNieveCe, FormatDoubleCompact(app.dlg_generador_porticos().coef_exposicion_nieve_ce(), 2)); RefreshAllWindows(ctx); return; }
    if (action == "GP_VANO_PREV") {
        if (app.dlg_generador_porticos().vano_activo_index() > 0) {
            app.dlg_generador_porticos().set_vano_activo_index(app.dlg_generador_porticos().vano_activo_index() - 1);
        }
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "GP_VANO_NEXT") {
        app.dlg_generador_porticos().set_vano_activo_index(app.dlg_generador_porticos().vano_activo_index() + 1);
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "GP_VANO_ADD") { app.dlg_generador_porticos().add_vano_adosado(); RefreshAllWindows(ctx); return; }
    if (action == "GP_VANO_DEL") { app.dlg_generador_porticos().remove_vano_activo(); RefreshAllWindows(ctx); return; }
    if (action == "GP_TOGGLE_CERR_CUB")   { app.dlg_generador_porticos().set_cerramiento_cubierta(!app.dlg_generador_porticos().cerramiento_cubierta()); RefreshAllWindows(ctx); return; }
    if (action == "GP_TOGGLE_CERR_LAT")   { app.dlg_generador_porticos().set_cerramiento_lateral(!app.dlg_generador_porticos().cerramiento_lateral()); RefreshAllWindows(ctx); return; }
    if (action == "GP_TOGGLE_APOYOS_EMP") { app.dlg_generador_porticos().config_mut().apoyos_empotrados = !app.dlg_generador_porticos().config().apoyos_empotrados; RefreshAllWindows(ctx); return; }
    if (action == "GP_COR_VANOS_1")       { app.dlg_generador_porticos().set_num_vanos_continuos_correa(1); RefreshAllWindows(ctx); return; }
    if (action == "GP_COR_VANOS_2")       { app.dlg_generador_porticos().set_num_vanos_continuos_correa(2); RefreshAllWindows(ctx); return; }
    if (action == "GP_COR_VANOS_3")       { app.dlg_generador_porticos().set_num_vanos_continuos_correa(3); RefreshAllWindows(ctx); return; }
    if (action == "GP_BTN_DIM_CORREAS")   { app.dlg_generador_porticos().dimensionar_correas_en_vivo(); RefreshAllWindows(ctx); return; }
    if (action == "GP_TOGGLE_NIEVE")      { app.dlg_generador_porticos().set_con_sobrecarga_nieve(!app.dlg_generador_porticos().con_sobrecarga_nieve()); RefreshAllWindows(ctx); return; }
    if (action == "GP_TOGGLE_VIENTO")     { app.dlg_generador_porticos().set_con_viento(!app.dlg_generador_porticos().con_viento()); RefreshAllWindows(ctx); return; }
    if (action == "GP_TOGGLE_HUECOS_CPI") { app.dlg_generador_porticos().set_con_huecos_presion_interior(!app.dlg_generador_porticos().con_huecos_presion_interior()); RefreshAllWindows(ctx); return; }
    if (action == "GP_CONFIRM_OK")        { app.confirm_generador_porticos_dialog(); RefreshAllWindows(ctx); return; }
    if (action == "IMP_CONFIRM_OK")       { app.confirm_importacion_dxf_ifc_dialog(); RefreshAllWindows(ctx); return; }

    // Fase 14 (A-039): Acciones de Consulta de Resultados 3D, Edición de Cimentación, Placas de Anclaje y Exportación a Disco
    if (action == "EDIT_RES3D_ESC_DEF")  { BeginEditField(ctx, GuiEditField::Res3dEscalaDeformada, FormatDoubleCompact(app.dlg_consulta_resultados_3d().factor_escala_deformada(), 1)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_RES3D_ESC_DIAG") { BeginEditField(ctx, GuiEditField::Res3dEscalaDiagramas, FormatDoubleCompact(app.dlg_consulta_resultados_3d().factor_escala_diagramas(), 2)); RefreshAllWindows(ctx); return; }
    if (action == "RES3D_CASO_HIP")      { app.dlg_consulta_resultados_3d().set_origen_caso(cad::ModoOrigenDeformada::HipotesisSimple); app.dlg_consulta_resultados_3d().set_caso_o_combinacion_id(1); RefreshAllWindows(ctx); return; }
    if (action == "RES3D_CASO_ELU")      { app.dlg_consulta_resultados_3d().seleccionar_combinacion_tipo(app.obra(), app.last_solver_summary(), "ELU"); RefreshAllWindows(ctx); return; }
    if (action == "RES3D_CASO_ELS")      { app.dlg_consulta_resultados_3d().seleccionar_combinacion_tipo(app.obra(), app.last_solver_summary(), "ELS"); RefreshAllWindows(ctx); return; }
    if (action == "RES3D_CASO_SISMO")    { app.dlg_consulta_resultados_3d().seleccionar_combinacion_tipo(app.obra(), app.last_solver_summary(), "Sismo"); RefreshAllWindows(ctx); return; }
    if (action == "RES3D_CASO_PANDEO")   { app.dlg_consulta_resultados_3d().seleccionar_combinacion_tipo(app.obra(), app.last_solver_summary(), "Pandeo"); RefreshAllWindows(ctx); return; }
    if (action == "RES3D_TOGGLE_BAR_DIAG"){ app.dlg_consulta_resultados_3d().set_mostrar_diagramas_barras(!app.dlg_consulta_resultados_3d().mostrar_diagramas_barras()); RefreshAllWindows(ctx); return; }
    if (action == "RES3D_TOGGLE_BAR_ENV"){ app.dlg_consulta_resultados_3d().set_usar_envolvente_barras(!app.dlg_consulta_resultados_3d().usar_envolvente_barras()); RefreshAllWindows(ctx); return; }
    if (action.rfind("RES3D_COMP_", 0) == 0) {
        const int cidx = std::stoi(action.substr(11));
        if (cidx >= 0 && cidx <= 7) {
            app.dlg_consulta_resultados_3d().set_componente_esfuerzo_barra(
                static_cast<cad::ComponenteEsfuerzoBarra>(cidx));
        }
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "RES3D_TOGGLE_LAM_ISO")   { app.dlg_consulta_resultados_3d().set_mostrar_isovalores_laminas(!app.dlg_consulta_resultados_3d().mostrar_isovalores_laminas()); RefreshAllWindows(ctx); return; }
    if (action == "RES3D_TOGGLE_LAM_SMOOTH"){ app.dlg_consulta_resultados_3d().set_suavizar_isovalores_en_nudos(!app.dlg_consulta_resultados_3d().suavizar_isovalores_en_nudos()); RefreshAllWindows(ctx); return; }
    if (action == "RES3D_TOGGLE_DEF")       { app.dlg_consulta_resultados_3d().set_mostrar_deformada_3d(!app.dlg_consulta_resultados_3d().mostrar_deformada_3d()); RefreshAllWindows(ctx); return; }
    if (action == "RES3D_TOGGLE_REAC")      { app.dlg_consulta_resultados_3d().set_mostrar_reacciones_apoyos(!app.dlg_consulta_resultados_3d().mostrar_reacciones_apoyos()); RefreshAllWindows(ctx); return; }
    if (action == "RES3D_TOGGLE_UTIL")      { app.dlg_consulta_resultados_3d().set_colorear_por_aprovechamiento(!app.dlg_consulta_resultados_3d().colorear_por_aprovechamiento()); RefreshAllWindows(ctx); return; }
    if (action == "RES3D_APPLY_LIVE") {
        app.confirm_consulta_resultados_3d_dialog();
        app.set_active_modal_dialog(ActiveModalDialog::ConsultaResultados3d);
        ctx->show_deformed_3d = app.dlg_consulta_resultados_3d().mostrar_deformada_3d();
        ctx->show_force_diagrams_3d = app.dlg_consulta_resultados_3d().mostrar_diagramas_barras();
        ctx->show_utilization_colors = app.dlg_consulta_resultados_3d().colorear_por_aprovechamiento();
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "RES3D_CONFIRM_OK") {
        app.confirm_consulta_resultados_3d_dialog();
        ctx->show_deformed_3d = app.dlg_consulta_resultados_3d().mostrar_deformada_3d();
        ctx->show_force_diagrams_3d = app.dlg_consulta_resultados_3d().mostrar_diagramas_barras();
        ctx->show_utilization_colors = app.dlg_consulta_resultados_3d().colorear_por_aprovechamiento();
        RefreshAllWindows(ctx);
        return;
    }

    if (action == "CIM_MODO_ZAPATA")   { app.dlg_edicion_cimentacion().load_zapata(app.obra(), app.last_foundation_model(), 0); RefreshAllWindows(ctx); return; }
    if (action == "CIM_MODO_ENCEPADO") { app.dlg_edicion_cimentacion().load_encepado(app.obra(), app.last_foundation_model(), 0); RefreshAllWindows(ctx); return; }
    if (action == "CIM_MODO_VIGA")     { app.dlg_edicion_cimentacion().load_viga(app.obra(), app.last_foundation_model(), 0); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CIM_ANCHO_X") {
        const auto& dc = app.dlg_edicion_cimentacion();
        const double v = (dc.modo() == ModoElementoCimentacionModal::Zapata) ? dc.zapata().ancho_x_m :
                         ((dc.modo() == ModoElementoCimentacionModal::Encepado) ? dc.encepado().ancho_x_m : dc.viga().seccion_armado.ancho_b_m);
        BeginEditField(ctx, GuiEditField::CimAnchoXM, FormatDoubleCompact(v, 2));
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "EDIT_CIM_LARGO_Y") {
        const auto& dc = app.dlg_edicion_cimentacion();
        const double v = (dc.modo() == ModoElementoCimentacionModal::Zapata) ? dc.zapata().ancho_y_m :
                         ((dc.modo() == ModoElementoCimentacionModal::Encepado) ? dc.encepado().ancho_y_m : dc.viga().longitud_eje_a_eje_m);
        BeginEditField(ctx, GuiEditField::CimLargoYM, FormatDoubleCompact(v, 2));
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "EDIT_CIM_CANTO_H") {
        const auto& dc = app.dlg_edicion_cimentacion();
        const double v = (dc.modo() == ModoElementoCimentacionModal::Zapata) ? dc.zapata().canto_total_m :
                         ((dc.modo() == ModoElementoCimentacionModal::Encepado) ? dc.encepado().canto_m : dc.viga().seccion_armado.canto_h_m);
        BeginEditField(ctx, GuiEditField::CimCantoHM, FormatDoubleCompact(v, 2));
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "EDIT_CIM_QADM") { BeginEditField(ctx, GuiEditField::CimTensionAdmKpa, FormatDoubleCompact(app.dlg_edicion_cimentacion().tension_admisible_terreno_kpa(), 1)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CIM_NX")   { BeginEditField(ctx, GuiEditField::CimNumBarrasX, std::to_string(app.dlg_edicion_cimentacion().zapata().parrilla_inferior.num_barras_x)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CIM_DX")   { BeginEditField(ctx, GuiEditField::CimDiametroXMm, FormatDoubleCompact(app.dlg_edicion_cimentacion().zapata().parrilla_inferior.diametro_x_mm, 0)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CIM_NY")   { BeginEditField(ctx, GuiEditField::CimNumBarrasY, std::to_string(app.dlg_edicion_cimentacion().zapata().parrilla_inferior.num_barras_y)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_CIM_DY")   { BeginEditField(ctx, GuiEditField::CimDiametroYMm, FormatDoubleCompact(app.dlg_edicion_cimentacion().zapata().parrilla_inferior.diametro_y_mm, 0)); RefreshAllWindows(ctx); return; }
    if (action == "CIM_BTN_CHECK_LIVE")  { app.dlg_edicion_cimentacion().comprobar_en_vivo(app.obra(), app.last_solver_summary()); RefreshAllWindows(ctx); return; }
    if (action == "CIM_BTN_DESIGN_LIVE") { app.dlg_edicion_cimentacion().dimensionar_en_vivo(app.obra(), app.last_solver_summary()); RefreshAllWindows(ctx); return; }
    if (action == "CIM_CONFIRM_OK")      { app.confirm_edicion_cimentacion_dialog(); RefreshAllWindows(ctx); return; }

    if (action == "EDIT_PA_LX")        { BeginEditField(ctx, GuiEditField::PlacaAnchoXMm, FormatDoubleCompact(app.dlg_edicion_placa_anclaje().placa().ancho_lx_mm, 0)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_PA_LY")        { BeginEditField(ctx, GuiEditField::PlacaLargoYMm, FormatDoubleCompact(app.dlg_edicion_placa_anclaje().placa().largo_ly_mm, 0)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_PA_ESP")       { BeginEditField(ctx, GuiEditField::PlacaEspesorMm, FormatDoubleCompact(app.dlg_edicion_placa_anclaje().placa().espesor_e_mm, 0)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_PA_NPERNOS")   { BeginEditField(ctx, GuiEditField::PlacaNumPernos, std::to_string(app.dlg_edicion_placa_anclaje().num_pernos_edicion())); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_PA_DPERNO")    { BeginEditField(ctx, GuiEditField::PlacaDiamPernoMm, FormatDoubleCompact(app.dlg_edicion_placa_anclaje().diametro_perno_mm(), 0)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_PA_LPERNO")    { BeginEditField(ctx, GuiEditField::PlacaLongPernoMm, FormatDoubleCompact(app.dlg_edicion_placa_anclaje().longitud_perno_mm(), 0)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_PA_SOLD_ALAS") { BeginEditField(ctx, GuiEditField::PlacaSoldAlasMm, FormatDoubleCompact(app.dlg_edicion_placa_anclaje().placa().garganta_soldadura_alas_mm, 1)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_PA_SOLD_ALMA") { BeginEditField(ctx, GuiEditField::PlacaSoldAlmaMm, FormatDoubleCompact(app.dlg_edicion_placa_anclaje().placa().garganta_soldadura_alma_mm, 1)); RefreshAllWindows(ctx); return; }
    if (action == "PA_TOGGLE_RIGIDIZADORES") { app.dlg_edicion_placa_anclaje().set_con_rigidizadores(!app.dlg_edicion_placa_anclaje().tiene_rigidizadores()); RefreshAllWindows(ctx); return; }
    if (action == "PA_ACERO_S235")     { app.dlg_edicion_placa_anclaje().set_acero_placa("S235", 235.0, 360.0); RefreshAllWindows(ctx); return; }
    if (action == "PA_ACERO_S275")     { app.dlg_edicion_placa_anclaje().set_acero_placa("S275", 275.0, 430.0); RefreshAllWindows(ctx); return; }
    if (action == "PA_ACERO_S355")     { app.dlg_edicion_placa_anclaje().set_acero_placa("S355", 355.0, 510.0); RefreshAllWindows(ctx); return; }
    if (action == "PA_BTN_CHECK_LIVE") { app.dlg_edicion_placa_anclaje().comprobar_en_vivo(app.obra(), app.last_solver_summary()); RefreshAllWindows(ctx); return; }
    if (action == "PA_BTN_DESIGN_LIVE"){ app.dlg_edicion_placa_anclaje().dimensionar_en_vivo(app.obra(), app.last_solver_summary()); RefreshAllWindows(ctx); return; }
    if (action == "PA_CONFIRM_OK")     { app.confirm_edicion_placa_anclaje_dialog(); RefreshAllWindows(ctx); return; }

    if (action == "EXP_CAT_LISTADOS")  { app.dlg_exportacion_fichero().set_categoria(CategoriaExportacionFichero::Listados); RefreshAllWindows(ctx); return; }
    if (action == "EXP_CAT_PLANOS")    { app.dlg_exportacion_fichero().set_categoria(CategoriaExportacionFichero::Planos); RefreshAllWindows(ctx); return; }
    if (action == "EXP_CAT_BIM")       { app.dlg_exportacion_fichero().set_categoria(CategoriaExportacionFichero::ModeloBim); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_EXP_PATH")     { BeginEditField(ctx, GuiEditField::ExportRutaFichero, app.dlg_exportacion_fichero().ruta_fichero_salida()); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_EXP_ESCALA")   { BeginEditField(ctx, GuiEditField::ExportEscalaPlano, FormatDoubleCompact(app.dlg_exportacion_fichero().escala_plano(), 0)); RefreshAllWindows(ctx); return; }
    if (action == "BTN_EXP_SAVE_AS") {
        wchar_t file_buf[MAX_PATH] = L"";
        const std::wstring cur_w = core::StringUtils::utf8_to_wide(app.dlg_exportacion_fichero().ruta_fichero_salida());
        wcsncpy_s(file_buf, cur_w.c_str(), _TRUNCATE);
        OPENFILENAMEW ofn{};
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = ctx->hwnd_main;
        ofn.lpstrFilter =
            L"Documentos PDF (*.pdf)\0*.pdf\0"
            L"Planos AutoCAD DXF (*.dxf)\0*.dxf\0"
            L"Modelos BIM IFC (*.ifc)\0*.ifc\0"
            L"Escenas 3D glTF 2.0 (*.gltf)\0*.gltf\0"
            L"Documentos Word / RTF / HTML (*.docx;*.rtf;*.html)\0*.docx;*.rtf;*.html\0"
            L"Tablas CSV y Texto (*.csv;*.txt;*.stp)\0*.csv;*.txt;*.stp\0"
            L"Todos los ficheros (*.*)\0*.*\0";
        ofn.lpstrFile = file_buf;
        ofn.nMaxFile = MAX_PATH;
        ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
        if (GetSaveFileNameW(&ofn)) {
            const std::filesystem::path p(file_buf);
            app.dlg_exportacion_fichero().set_ruta_fichero_salida(p.string());
        }
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "EXP_CONFIRM_OK")    { app.confirm_exportacion_fichero_dialog(); RefreshAllWindows(ctx); return; }

    // Fase 15 (A-040 / A-041): Acciones de Editores Modales de Pilares H.A., Vigas H.A., Uniones Metálicas, Gestión `.ed3` y Menú Contextual 3D
    if (action.rfind("CTX3D_ITEM_", 0) == 0) {
        const std::size_t idx = static_cast<std::size_t>(std::stoul(action.substr(11)));
        app.execute_context_menu_item(idx);
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "PIL_PREV") {
        auto& dp = app.dlg_editor_pilar_hormigon();
        if (dp.pilar_index() > 0) dp.select_pilar_index(app.obra_mut(), app.last_solver_summary(), dp.pilar_index() - 1);
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "PIL_NEXT") {
        auto& dp = app.dlg_editor_pilar_hormigon();
        dp.select_pilar_index(app.obra_mut(), app.last_solver_summary(), dp.pilar_index() + 1);
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "PIL_TOGGLE_LOCK") {
        auto& dp = app.dlg_editor_pilar_hormigon();
        dp.set_bloqueado_armado(!dp.bloqueado_armado());
        dp.recalcular_en_vivo(app.obra(), app.last_solver_summary());
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "EDIT_PIL_BX")     { BeginEditField(ctx, GuiEditField::PilarAnchoXM, FormatDoubleCompact(app.dlg_editor_pilar_hormigon().tramo_activo().ancho_x_m, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_PIL_BY")     { BeginEditField(ctx, GuiEditField::PilarAnchoYM, FormatDoubleCompact(app.dlg_editor_pilar_hormigon().tramo_activo().ancho_y_m, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_PIL_NESQ")   { BeginEditField(ctx, GuiEditField::PilarNumEsquinas, std::to_string(app.dlg_editor_pilar_hormigon().armado_activo().num_barras_esquina)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_PIL_DESQ")   { BeginEditField(ctx, GuiEditField::PilarDiamEsquinaMm, std::to_string(app.dlg_editor_pilar_hormigon().armado_activo().diametro_esquina_mm)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_PIL_NCX")    { BeginEditField(ctx, GuiEditField::PilarNumCaraX, std::to_string(app.dlg_editor_pilar_hormigon().armado_activo().num_barras_cara_x)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_PIL_DCX")    { BeginEditField(ctx, GuiEditField::PilarDiamCaraXMm, std::to_string(app.dlg_editor_pilar_hormigon().armado_activo().diametro_cara_x_mm)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_PIL_NCY")    { BeginEditField(ctx, GuiEditField::PilarNumCaraY, std::to_string(app.dlg_editor_pilar_hormigon().armado_activo().num_barras_cara_y)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_PIL_DCY")    { BeginEditField(ctx, GuiEditField::PilarDiamCaraYMm, std::to_string(app.dlg_editor_pilar_hormigon().armado_activo().diametro_cara_y_mm)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_PIL_DEST")   { BeginEditField(ctx, GuiEditField::PilarDiamEstriboMm, std::to_string(app.dlg_editor_pilar_hormigon().armado_activo().diametro_estribo_mm)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_PIL_SEPC")   { BeginEditField(ctx, GuiEditField::PilarSepCentralCm, FormatDoubleCompact(app.dlg_editor_pilar_hormigon().armado_activo().separacion_zona_central_cm, 1)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_PIL_SEPCRIT"){ BeginEditField(ctx, GuiEditField::PilarSepCriticaCm, FormatDoubleCompact(app.dlg_editor_pilar_hormigon().armado_activo().separacion_zona_critica_cm, 1)); RefreshAllWindows(ctx); return; }
    if (action == "PIL_BTN_CHECK_LIVE")  { app.dlg_editor_pilar_hormigon().recalcular_en_vivo(app.obra(), app.last_solver_summary()); RefreshAllWindows(ctx); return; }
    if (action == "PIL_BTN_DESIGN_LIVE") { app.dlg_editor_pilar_hormigon().dimensionar_en_vivo(app.obra_mut(), app.last_solver_summary(), false); RefreshAllWindows(ctx); return; }
    if (action == "PIL_CONFIRM_OK")      { app.confirm_editor_pilar_hormigon_dialog(); RefreshAllWindows(ctx); return; }

    if (action == "VIG_TOGGLE_LOCK") {
        auto& dv = app.dlg_editor_viga_hormigon();
        dv.set_bloqueado_armado(!dv.bloqueado_armado());
        dv.recalcular_en_vivo(app.obra(), app.last_solver_summary());
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "EDIT_VIG_B")      { BeginEditField(ctx, GuiEditField::VigaAnchoBM, FormatDoubleCompact(app.dlg_editor_viga_hormigon().vano_activo().ancho_alma_b_m, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_VIG_H")      { BeginEditField(ctx, GuiEditField::VigaCantoHM, FormatDoubleCompact(app.dlg_editor_viga_hormigon().vano_activo().canto_total_h_m, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_VIG_NMSUP")  { BeginEditField(ctx, GuiEditField::VigaNumMontajeSup, std::to_string(app.dlg_editor_viga_hormigon().armado_activo().num_montaje_sup)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_VIG_DMSUP")  { BeginEditField(ctx, GuiEditField::VigaDiamMontajeSupMm, std::to_string(app.dlg_editor_viga_hormigon().armado_activo().diametro_montaje_sup_mm)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_VIG_NMINF")  { BeginEditField(ctx, GuiEditField::VigaNumMontajeInf, std::to_string(app.dlg_editor_viga_hormigon().armado_activo().num_montaje_inf)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_VIG_DMINF")  { BeginEditField(ctx, GuiEditField::VigaDiamMontajeInfMm, std::to_string(app.dlg_editor_viga_hormigon().armado_activo().diametro_montaje_inf_mm)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_VIG_NRIZQ")  { BeginEditField(ctx, GuiEditField::VigaNumRefSupIzq, std::to_string(app.dlg_editor_viga_hormigon().armado_activo().num_ref_sup_izq)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_VIG_DRIZQ")  { BeginEditField(ctx, GuiEditField::VigaDiamRefSupIzqMm, std::to_string(app.dlg_editor_viga_hormigon().armado_activo().diametro_ref_sup_izq_mm)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_VIG_NRDER")  { BeginEditField(ctx, GuiEditField::VigaNumRefSupDer, std::to_string(app.dlg_editor_viga_hormigon().armado_activo().num_ref_sup_der)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_VIG_DRDER")  { BeginEditField(ctx, GuiEditField::VigaDiamRefSupDerMm, std::to_string(app.dlg_editor_viga_hormigon().armado_activo().diametro_ref_sup_der_mm)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_VIG_NRVANO") { BeginEditField(ctx, GuiEditField::VigaNumRefInfVano, std::to_string(app.dlg_editor_viga_hormigon().armado_activo().num_ref_inf_vano)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_VIG_DRVANO") { BeginEditField(ctx, GuiEditField::VigaDiamRefInfVanoMm, std::to_string(app.dlg_editor_viga_hormigon().armado_activo().diametro_ref_inf_vano_mm)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_VIG_NPIEL")  { BeginEditField(ctx, GuiEditField::VigaNumPielCara, std::to_string(app.dlg_editor_viga_hormigon().armado_activo().num_barras_piel_por_cara)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_VIG_DPIEL")  { BeginEditField(ctx, GuiEditField::VigaDiamPielMm, std::to_string(app.dlg_editor_viga_hormigon().armado_activo().diametro_piel_mm)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_VIG_DEST")   { BeginEditField(ctx, GuiEditField::VigaDiamEstriboMm, std::to_string(app.dlg_editor_viga_hormigon().armado_activo().diametro_estribo_mm)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_VIG_SEPE")   { BeginEditField(ctx, GuiEditField::VigaSepExtremosCm, FormatDoubleCompact(app.dlg_editor_viga_hormigon().armado_activo().sep_extremo_izq_cm, 1)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_VIG_SEPC")   { BeginEditField(ctx, GuiEditField::VigaSepCentralCm, FormatDoubleCompact(app.dlg_editor_viga_hormigon().armado_activo().sep_central_cm, 1)); RefreshAllWindows(ctx); return; }
    if (action == "VIG_BTN_CHECK_LIVE")  { app.dlg_editor_viga_hormigon().recalcular_en_vivo(app.obra(), app.last_solver_summary()); RefreshAllWindows(ctx); return; }
    if (action == "VIG_BTN_DESIGN_LIVE") { app.dlg_editor_viga_hormigon().dimensionar_en_vivo(app.obra_mut(), app.last_solver_summary()); RefreshAllWindows(ctx); return; }
    if (action == "VIG_CONFIRM_OK")      { app.confirm_editor_viga_hormigon_dialog(); RefreshAllWindows(ctx); return; }

    if (action == "UNI_TIPO_ATORN")     { app.dlg_editor_union_metalica().set_es_atornillada(true); app.dlg_editor_union_metalica().comprobar_en_vivo(app.obra(), app.last_solver_summary()); RefreshAllWindows(ctx); return; }
    if (action == "UNI_TIPO_SOLD")      { app.dlg_editor_union_metalica().set_es_atornillada(false); app.dlg_editor_union_metalica().comprobar_en_vivo(app.obra(), app.last_solver_summary()); RefreshAllWindows(ctx); return; }
    if (action == "UNI_TOGGLE_CARTELA") { app.dlg_editor_union_metalica().set_cartela_inferior(!app.dlg_editor_union_metalica().union_actual().lleva_cartela_inferior); app.dlg_editor_union_metalica().comprobar_en_vivo(app.obra(), app.last_solver_summary()); RefreshAllWindows(ctx); return; }
    if (action == "UNI_TOGGLE_LOCK")    { app.dlg_editor_union_metalica().set_bloqueada(!app.dlg_editor_union_metalica().bloqueada()); RefreshAllWindows(ctx); return; }
    if (action == "UNI_CLASE_88") {
        auto& du = app.dlg_editor_union_metalica();
        du.set_tornilleria(du.diametro_tornillo(), connections::ClaseAceroTornillo::Clase_8_8, du.filas_tornillos(), du.columnas_tornillos(), du.tornillos_pretensados());
        du.comprobar_en_vivo(app.obra(), app.last_solver_summary());
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "UNI_CLASE_109") {
        auto& du = app.dlg_editor_union_metalica();
        du.set_tornilleria(du.diametro_tornillo(), connections::ClaseAceroTornillo::Clase_10_9, du.filas_tornillos(), du.columnas_tornillos(), du.tornillos_pretensados());
        du.comprobar_en_vivo(app.obra(), app.last_solver_summary());
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "UNI_TOGGLE_HV") {
        auto& du = app.dlg_editor_union_metalica();
        du.set_tornilleria(du.diametro_tornillo(), du.clase_tornillo(), du.filas_tornillos(), du.columnas_tornillos(), !du.tornillos_pretensados());
        du.comprobar_en_vivo(app.obra(), app.last_solver_summary());
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "EDIT_UNI_CH_W")   { BeginEditField(ctx, GuiEditField::UnionChapaAnchoMm, FormatDoubleCompact(app.dlg_editor_union_metalica().chapa_ancho_mm(), 0)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_UNI_CH_H")   { BeginEditField(ctx, GuiEditField::UnionChapaAltoMm, FormatDoubleCompact(app.dlg_editor_union_metalica().chapa_alto_mm(), 0)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_UNI_CH_E")   { BeginEditField(ctx, GuiEditField::UnionChapaEspesorMm, FormatDoubleCompact(app.dlg_editor_union_metalica().chapa_espesor_mm(), 0)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_UNI_FILAS")  { BeginEditField(ctx, GuiEditField::UnionFilasTornillos, std::to_string(app.dlg_editor_union_metalica().filas_tornillos())); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_UNI_COLS")   { BeginEditField(ctx, GuiEditField::UnionColsTornillos, std::to_string(app.dlg_editor_union_metalica().columnas_tornillos())); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_UNI_SOLD_A") { BeginEditField(ctx, GuiEditField::UnionGargantaSoldMm, FormatDoubleCompact(app.dlg_editor_union_metalica().garganta_soldadura_mm(), 1)); RefreshAllWindows(ctx); return; }
    if (action == "UNI_BTN_CHECK_LIVE")  { app.dlg_editor_union_metalica().comprobar_en_vivo(app.obra(), app.last_solver_summary()); RefreshAllWindows(ctx); return; }
    if (action == "UNI_BTN_DESIGN_LIVE") { app.dlg_editor_union_metalica().dimensionar_en_vivo(app.obra(), app.last_solver_summary()); RefreshAllWindows(ctx); return; }
    if (action == "UNI_CONFIRM_OK")      { app.confirm_editor_union_metalica_dialog(); RefreshAllWindows(ctx); return; }

    if (action == "EDIT_ED3_PATH") { BeginEditField(ctx, GuiEditField::Ed3RutaFichero, app.dlg_gestion_archivos_ed3().ruta_fichero_ed3()); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_ED3_DESC") { BeginEditField(ctx, GuiEditField::Ed3DescripcionObra, app.dlg_gestion_archivos_ed3().descripcion_obra()); RefreshAllWindows(ctx); return; }
    if (action.rfind("ED3_MRU_SELECT_", 0) == 0) {
        const std::size_t idx = static_cast<std::size_t>(std::stoul(action.substr(15)));
        app.dlg_gestion_archivos_ed3().set_selected_recent_index(app.welcome_screen(), idx);
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "BTN_ED3_BROWSE_OPEN" || action == "BTN_ED3_BROWSE_SAVE" || action == "BTN_FILE_SAVE_ED3") {
        wchar_t file_buf[MAX_PATH] = L"";
        const std::string init_p = !app.dlg_gestion_archivos_ed3().ruta_fichero_ed3().empty()
                                       ? app.dlg_gestion_archivos_ed3().ruta_fichero_ed3()
                                       : (app.obra().datos_generales().clave + ".ed3");
        const std::wstring cur_w = core::StringUtils::utf8_to_wide(init_p);
        wcsncpy_s(file_buf, cur_w.c_str(), _TRUNCATE);
        OPENFILENAMEW ofn{};
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = ctx->hwnd_main;
        ofn.lpstrFilter = L"Obras de CYPE 3D (*.ed3)\0*.ed3\0Todos los ficheros (*.*)\0*.*\0";
        ofn.lpstrFile = file_buf;
        ofn.nMaxFile = MAX_PATH;
        ofn.lpstrDefExt = L"ed3";
        if (action == "BTN_ED3_BROWSE_OPEN") {
            ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
            if (GetOpenFileNameW(&ofn)) {
                app.dlg_gestion_archivos_ed3().set_ruta_fichero_ed3(std::filesystem::path(file_buf).string());
            }
        } else {
            ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
            if (GetSaveFileNameW(&ofn)) {
                const std::filesystem::path p(file_buf);
                app.dlg_gestion_archivos_ed3().set_ruta_fichero_ed3(p.string());
                if (action == "BTN_FILE_SAVE_ED3") {
                    app.save_active_obra_ed3_as(p);
                }
            }
        }
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "ED3_CONFIRM_OPEN") { app.confirm_gestion_archivos_ed3_open(); RefreshAllWindows(ctx); return; }
    if (action == "ED3_CONFIRM_SAVE") { app.confirm_gestion_archivos_ed3_save(); RefreshAllWindows(ctx); return; }

    // Fase 16 (A-043, A-044, A-045): Acciones interactivas de Rejilla 3D, Pushover N2, Fuego y Opciones de Cimentación
    if (action == "EDIT_REJ_PASO_X") { BeginEditField(ctx, GuiEditField::RejillaPasoXM, FormatDoubleCompact(app.dlg_rejilla_trabajo().paso_x_m(), 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_REJ_PASO_Y") { BeginEditField(ctx, GuiEditField::RejillaPasoYM, FormatDoubleCompact(app.dlg_rejilla_trabajo().paso_y_m(), 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_REJ_NUM_X")  { BeginEditField(ctx, GuiEditField::RejillaNumLineasX, std::to_string(app.dlg_rejilla_trabajo().num_lineas_x())); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_REJ_NUM_Y")  { BeginEditField(ctx, GuiEditField::RejillaNumLineasY, std::to_string(app.dlg_rejilla_trabajo().num_lineas_y())); RefreshAllWindows(ctx); return; }
    if (action == "CHK_REJ_VISIBLE") { app.dlg_rejilla_trabajo().set_visible(!app.dlg_rejilla_trabajo().visible()); RefreshAllWindows(ctx); return; }
    if (action == "REJ_CONFIRM_OK")  { app.confirm_rejilla_trabajo_dialog(); RefreshAllWindows(ctx); return; }

    if (action == "EDIT_PO_NUDO_CTRL") { BeginEditField(ctx, GuiEditField::PushoverNudoCtrlId, std::to_string(app.dlg_pushover_capacidad().nudo_control_id())); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_PO_PASOS")     { BeginEditField(ctx, GuiEditField::PushoverNumPasos, std::to_string(app.dlg_pushover_capacidad().num_pasos())); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_PO_DESP_MAX")  { BeginEditField(ctx, GuiEditField::PushoverDespMaxM, FormatDoubleCompact(app.dlg_pushover_capacidad().desplazamiento_objetivo_max_m(), 3)); RefreshAllWindows(ctx); return; }
    if (action == "BTN_PO_DIR_X")      { app.dlg_pushover_capacidad().set_direccion_empuje({1.0, 0.0, 0.0}); app.open_pushover_capacidad_dialog(); RefreshAllWindows(ctx); return; }
    if (action == "BTN_PO_DIR_Y")      { app.dlg_pushover_capacidad().set_direccion_empuje({0.0, 1.0, 0.0}); app.open_pushover_capacidad_dialog(); RefreshAllWindows(ctx); return; }
    if (action == "BTN_PO_RECALC")     { app.open_pushover_capacidad_dialog(); RefreshAllWindows(ctx); return; }
    if (action == "PO_CONFIRM_OK")     { app.confirm_pushover_capacidad_dialog(); RefreshAllWindows(ctx); return; }

    if (action == "CHK_FUEGO_ACTIVO")   { app.dlg_resistencia_fuego().set_comprobar_fuego_activo(!app.dlg_resistencia_fuego().comprobar_fuego_activo()); RefreshAllWindows(ctx); return; }
    if (action == "RAD_FUEGO_4CARAS")   { app.dlg_resistencia_fuego().set_caras_expuestas(4); RefreshAllWindows(ctx); return; }
    if (action == "RAD_FUEGO_3CARAS")   { app.dlg_resistencia_fuego().set_caras_expuestas(3); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_FUEGO_ESP_MM")  { BeginEditField(ctx, GuiEditField::FuegoEspesorRevMm, FormatDoubleCompact(app.dlg_resistencia_fuego().espesor_revestimiento_mm(), 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_FUEGO_TEMP_C")  { BeginEditField(ctx, GuiEditField::FuegoTempCriticaBarraC, FormatDoubleCompact(app.dlg_resistencia_fuego().temperatura_critica_c(), 1)); RefreshAllWindows(ctx); return; }
    if (action == "CHK_FUEGO_ALL_BARS") { app.dlg_resistencia_fuego().set_aplicar_a_toda_la_obra(!app.dlg_resistencia_fuego().aplicar_a_toda_la_obra()); RefreshAllWindows(ctx); return; }
    if (action == "FUEGO_CONFIRM_OK")   { app.confirm_resistencia_fuego_dialog(); RefreshAllWindows(ctx); return; }

    if (action == "OPCCIM_TAB_0")          { app.dlg_opciones_cimentacion().set_active_tab_index(0); RefreshAllWindows(ctx); return; }
    if (action == "OPCCIM_TAB_1")          { app.dlg_opciones_cimentacion().set_active_tab_index(1); RefreshAllWindows(ctx); return; }
    if (action == "OPCCIM_TAB_2")          { app.dlg_opciones_cimentacion().set_active_tab_index(2); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_OPCCIM_REC_INF")   { BeginEditField(ctx, GuiEditField::OpcCimRecInfMm, FormatDoubleCompact(app.dlg_opciones_cimentacion().opciones().recubrimiento_inferior_mm, 1)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_OPCCIM_REC_LAT")   { BeginEditField(ctx, GuiEditField::OpcCimRecLatMm, FormatDoubleCompact(app.dlg_opciones_cimentacion().opciones().recubrimiento_lateral_mm, 1)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_OPCCIM_LIMP")      { BeginEditField(ctx, GuiEditField::OpcCimLimpiezaM, FormatDoubleCompact(app.dlg_opciones_cimentacion().opciones().espesor_hormigon_limpieza_m, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_OPCCIM_MERMA")     { BeginEditField(ctx, GuiEditField::OpcCimMermaPct, FormatDoubleCompact(app.dlg_opciones_cimentacion().opciones().porcentaje_mermas_acero, 1)); RefreshAllWindows(ctx); return; }
    if (action == "CHK_OPCCIM_FISURACION") { auto& o = app.dlg_opciones_cimentacion().opciones_mut(); o.comprobar_fisuracion = !o.comprobar_fisuracion; RefreshAllWindows(ctx); return; }
    if (action == "OPCCIM_CONFIRM_OK")     { app.confirm_opciones_cimentacion_dialog(); RefreshAllWindows(ctx); return; }

    // Fase 17 y Fase 18: Acciones de Láminas MEF, Capas/Referencias, Niveles/Plantas, Tirantes/Rótulas y Compositor de Planos
    if (action == "LAMMEF_TOGGLE_INT")     { app.dlg_propiedades_lamina_mef().set_invertir_eje_z(!app.dlg_propiedades_lamina_mef().invertir_eje_z()); RefreshAllWindows(ctx); return; }
    if (action == "LAMMEF_TOGGLE_ALL")     { app.dlg_propiedades_lamina_mef().set_aplicar_vinc_a_todas_las_aristas(!app.dlg_propiedades_lamina_mef().aplicar_vinc_a_todas_las_aristas()); RefreshAllWindows(ctx); return; }
    if (action == "REF_TOGGLE_NUDOS")      { auto& r = app.dlg_gestion_capas_referencias().referencias_mut(); r.mostrar_numeracion_nudos = !r.mostrar_numeracion_nudos; RefreshAllWindows(ctx); return; }
    if (action == "REF_TOGGLE_BARRAS")     { auto& r = app.dlg_gestion_capas_referencias().referencias_mut(); r.mostrar_numeracion_barras = !r.mostrar_numeracion_barras; RefreshAllWindows(ctx); return; }
    if (action == "REF_TOGGLE_PERFIL")     { auto& r = app.dlg_gestion_capas_referencias().referencias_mut(); r.mostrar_perfil_barras = !r.mostrar_perfil_barras; RefreshAllWindows(ctx); return; }
    if (action == "REF_TOGGLE_LONG")       { auto& r = app.dlg_gestion_capas_referencias().referencias_mut(); r.mostrar_longitud_barras = !r.mostrar_longitud_barras; RefreshAllWindows(ctx); return; }
    if (action == "REF_TOGGLE_ETIQ")       { auto& r = app.dlg_gestion_capas_referencias().referencias_mut(); r.mostrar_etiquetas_pilares_vigas = !r.mostrar_etiquetas_pilares_vigas; RefreshAllWindows(ctx); return; }
    if (action == "REF_TOGGLE_COLOR_CAPAS"){ app.dlg_gestion_capas_referencias().set_representar_usando_colores_capas(!app.dlg_gestion_capas_referencias().representar_usando_colores_capas()); RefreshAllWindows(ctx); return; }

    if (action == "NIV_TOGGLE_VISTAS2D")   { app.dlg_niveles_plantas().set_generar_vistas_2d_al_aplicar(!app.dlg_niveles_plantas().generar_vistas_2d_al_aplicar()); RefreshAllWindows(ctx); return; }
    if (action == "NIV_ADD_LEVEL")         {
        double next_z = 3.0;
        if (!app.dlg_niveles_plantas().niveles().empty()) next_z = app.dlg_niveles_plantas().niveles().back().cota_z_m + 3.0;
        app.dlg_niveles_plantas().add_nivel("Planta +" + FormatDoubleCompact(next_z, 2) + " m", next_z, 3.0, static_cast<std::uint32_t>(app.dlg_niveles_plantas().niveles().size() + 1));
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "NIV_DEL_LEVEL")         { app.dlg_niveles_plantas().delete_selected_nivel(); RefreshAllWindows(ctx); return; }

    if (action == "TIRROT_TAB_0")          { app.dlg_cuadros_tirantes_rotulas().set_active_tab_index(0); RefreshAllWindows(ctx); return; }
    if (action == "TIRROT_TAB_1")          { app.dlg_cuadros_tirantes_rotulas().set_active_tab_index(1); RefreshAllWindows(ctx); return; }
    if (action == "TIRROT_DETECT_ALL")     { app.dlg_cuadros_tirantes_rotulas().detectar_y_registrar_todos_los_cuadros_tirantes(app.obra_mut()); RefreshAllWindows(ctx); return; }
    if (action == "TIRROT_ASSIGN_HINGE")   { app.dlg_cuadros_tirantes_rotulas().asignar_rotula_activa_a_barras_seleccionadas(app.obra_mut()); RefreshAllWindows(ctx); return; }

    if (action == "PLAN_CHK_3D")   { app.dlg_compositor_planos_obra().set_incluir_estructura_3d(!app.dlg_compositor_planos_obra().incluir_estructura_3d()); app.dlg_compositor_planos_obra().recomponer_en_vivo(app.obra(), &app.last_baseplates(), &app.last_connections(), &app.last_foundation_model()); RefreshAllWindows(ctx); return; }
    if (action == "PLAN_CHK_PORT") { app.dlg_compositor_planos_obra().set_incluir_porticos_vigas(!app.dlg_compositor_planos_obra().incluir_porticos_vigas()); app.dlg_compositor_planos_obra().recomponer_en_vivo(app.obra(), &app.last_baseplates(), &app.last_connections(), &app.last_foundation_model()); RefreshAllWindows(ctx); return; }
    if (action == "PLAN_CHK_PIL")  { app.dlg_compositor_planos_obra().set_incluir_cuadro_pilares(!app.dlg_compositor_planos_obra().incluir_cuadro_pilares()); app.dlg_compositor_planos_obra().recomponer_en_vivo(app.obra(), &app.last_baseplates(), &app.last_connections(), &app.last_foundation_model()); RefreshAllWindows(ctx); return; }
    if (action == "PLAN_CHK_UNI")  { app.dlg_compositor_planos_obra().set_incluir_uniones_metalicas(!app.dlg_compositor_planos_obra().incluir_uniones_metalicas()); app.dlg_compositor_planos_obra().recomponer_en_vivo(app.obra(), &app.last_baseplates(), &app.last_connections(), &app.last_foundation_model()); RefreshAllWindows(ctx); return; }
    if (action == "PLAN_CHK_PLAC") { app.dlg_compositor_planos_obra().set_incluir_placas_anclaje(!app.dlg_compositor_planos_obra().incluir_placas_anclaje()); app.dlg_compositor_planos_obra().recomponer_en_vivo(app.obra(), &app.last_baseplates(), &app.last_connections(), &app.last_foundation_model()); RefreshAllWindows(ctx); return; }
    if (action == "PLAN_CHK_CIM")  { app.dlg_compositor_planos_obra().set_incluir_planta_cimentacion(!app.dlg_compositor_planos_obra().incluir_planta_cimentacion()); app.dlg_compositor_planos_obra().recomponer_en_vivo(app.obra(), &app.last_baseplates(), &app.last_connections(), &app.last_foundation_model()); RefreshAllWindows(ctx); return; }
    if (action == "PLAN_CHK_DET")  { app.dlg_compositor_planos_obra().toggle_detalle_constructivo("EAC001"); app.dlg_compositor_planos_obra().recomponer_en_vivo(app.obra(), &app.last_baseplates(), &app.last_connections(), &app.last_foundation_model()); RefreshAllWindows(ctx); return; }
    if (action == "PLAN_CHK_MED")  { app.dlg_compositor_planos_obra().set_incluir_cuadro_mediciones(!app.dlg_compositor_planos_obra().incluir_cuadro_mediciones()); app.dlg_compositor_planos_obra().recomponer_en_vivo(app.obra(), &app.last_baseplates(), &app.last_connections(), &app.last_foundation_model()); RefreshAllWindows(ctx); return; }
    if (action == "PLAN_EXP_DXF")  { app.confirm_compositor_planos_obra_dialog("DXF"); RefreshAllWindows(ctx); return; }
    if (action == "PLAN_EXP_SVG")  { app.confirm_compositor_planos_obra_dialog("SVG"); RefreshAllWindows(ctx); return; }
    if (action == "PLAN_EXP_PDF")  { app.confirm_compositor_planos_obra_dialog("PDF"); RefreshAllWindows(ctx); return; }

    // Fase 19 (A-052, A-053, A-054): Acciones de Gestión de Vistas MDI, Piezas/Agrupaciones/Flecha y Configurador de Listados por Capítulos
    if (action == "MDI_MODO_3D_GEN")  { app.dlg_gestion_vistas_mdi().set_modo_creacion(ModoCreacionVistaMdi::Vista3dGeneral); RefreshAllWindows(ctx); return; }
    if (action == "MDI_MODO_3D_PAR")  { app.dlg_gestion_vistas_mdi().set_modo_creacion(ModoCreacionVistaMdi::Vista3dParcialSeleccion); RefreshAllWindows(ctx); return; }
    if (action == "MDI_MODO_2D_XY")   { app.dlg_gestion_vistas_mdi().set_modo_creacion(ModoCreacionVistaMdi::Vista2dOrtogonalXY); RefreshAllWindows(ctx); return; }
    if (action == "MDI_MODO_2D_XZ")   { app.dlg_gestion_vistas_mdi().set_modo_creacion(ModoCreacionVistaMdi::Vista2dOrtogonalXZ); RefreshAllWindows(ctx); return; }
    if (action == "MDI_MODO_2D_YZ")   { app.dlg_gestion_vistas_mdi().set_modo_creacion(ModoCreacionVistaMdi::Vista2dOrtogonalYZ); RefreshAllWindows(ctx); return; }
    if (action == "MDI_MODO_2D_3PT")  { app.dlg_gestion_vistas_mdi().set_modo_creacion(ModoCreacionVistaMdi::Vista2dPlano3Puntos); RefreshAllWindows(ctx); return; }
    if (action == "MDI_MODO_2D_PORT") { app.dlg_gestion_vistas_mdi().set_modo_creacion(ModoCreacionVistaMdi::Vista2dPortico2Nudos); RefreshAllWindows(ctx); return; }
    if (action == "MDI_BTN_CREATE_VIEW") { app.dlg_gestion_vistas_mdi().crear_nueva_vista(app.obra(), app.mdi_manager()); RefreshAllWindows(ctx); return; }
    if (action.rfind("MDI_SEL_VIEW_", 0) == 0) {
        const std::size_t idx = static_cast<std::size_t>(std::stoul(action.substr(13)));
        app.dlg_gestion_vistas_mdi().set_selected_view_index(app.mdi_manager(), idx);
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "MDI_BTN_ACTIVATE") { app.dlg_gestion_vistas_mdi().activar_vista_seleccionada(app.mdi_manager()); RefreshAllWindows(ctx); return; }
    if (action == "MDI_BTN_RENAME")   { app.dlg_gestion_vistas_mdi().renombrar_vista_seleccionada(app.mdi_manager()); RefreshAllWindows(ctx); return; }
    if (action == "MDI_BTN_CLOSE")    { app.dlg_gestion_vistas_mdi().cerrar_vista_seleccionada(app.mdi_manager()); RefreshAllWindows(ctx); return; }
    if (action == "MDI_BTN_CASCADE")  { app.dlg_gestion_vistas_mdi().disponer_cascada(app.mdi_manager()); RefreshAllWindows(ctx); return; }
    if (action == "MDI_BTN_TILE_H")   { app.dlg_gestion_vistas_mdi().disponer_mosaico_horizontal(app.mdi_manager()); RefreshAllWindows(ctx); return; }
    if (action == "MDI_BTN_TILE_V")   { app.dlg_gestion_vistas_mdi().disponer_mosaico_vertical(app.mdi_manager()); RefreshAllWindows(ctx); return; }

    if (action == "PAF_TAB_0")             { app.dlg_piezas_agrupaciones_flecha().set_active_tab_index(0); RefreshAllWindows(ctx); return; }
    if (action == "PAF_TAB_1")             { app.dlg_piezas_agrupaciones_flecha().set_active_tab_index(1); RefreshAllWindows(ctx); return; }
    if (action == "PAF_TAB_2")             { app.dlg_piezas_agrupaciones_flecha().set_active_tab_index(2); RefreshAllWindows(ctx); return; }
    if (action == "PAF_BTN_CREATE_PIEZA")  { app.push_obra_undo_snapshot("Crear pieza continua"); app.dlg_piezas_agrupaciones_flecha().crear_pieza_continua(app.obra_mut()); RefreshAllWindows(ctx); return; }
    if (action == "PAF_BTN_SPLIT_PIEZA")   { app.push_obra_undo_snapshot("Dividir pieza continua"); app.dlg_piezas_agrupaciones_flecha().dividir_pieza_seleccionada(app.obra_mut()); RefreshAllWindows(ctx); return; }
    if (action == "PAF_BTN_GROUP_BARS")    { app.push_obra_undo_snapshot("Agrupar barras"); app.dlg_piezas_agrupaciones_flecha().agrupar_barras_seleccionadas(app.obra_mut()); RefreshAllWindows(ctx); return; }
    if (action == "PAF_BTN_UNGROUP_BARS")  { app.push_obra_undo_snapshot("Desagrupar barras"); app.dlg_piezas_agrupaciones_flecha().desagrupar_seleccionada(app.obra_mut()); RefreshAllWindows(ctx); return; }
    if (action == "PAF_BTN_CREATE_FLECHA") { app.push_obra_undo_snapshot("Crear grupo de flecha"); app.dlg_piezas_agrupaciones_flecha().crear_grupo_flecha_continuo(app.obra_mut()); RefreshAllWindows(ctx); return; }
    if (action == "PAF_BTN_FLECHA_SEC")    { app.dlg_piezas_agrupaciones_flecha().set_tipo_medicion_flecha(model::TipoMedicionFlecha::SecanteEntreExtremos); RefreshAllWindows(ctx); return; }
    if (action == "PAF_BTN_FLECHA_TAN")    { app.dlg_piezas_agrupaciones_flecha().set_tipo_medicion_flecha(model::TipoMedicionFlecha::TangenteExtremoInicial); RefreshAllWindows(ctx); return; }
    if (action == "PAF_BTN_CHECK_FLECHA")  { app.dlg_piezas_agrupaciones_flecha().comprobar_flecha_combinada_grupo(app.obra(), app.last_solver_summary(), 0); RefreshAllWindows(ctx); return; }

    if (action.rfind("LIST_TOGGLE_CAP_", 0) == 0) {
        const std::size_t idx = static_cast<std::size_t>(std::stoul(action.substr(16)));
        app.dlg_configurador_listados_obra().toggle_capitulo_index(idx);
        app.dlg_configurador_listados_obra().regenerar_previsualizacion(
            app.obra(), &app.last_solver_summary(), &app.last_design_summary(),
            &app.last_baseplates(), &app.last_connections(), &app.last_foundation_model());
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "LIST_BTN_ALL_ON" || action == "LIST_BTN_ALL_OFF") {
        app.dlg_configurador_listados_obra().seleccionar_todos_los_capitulos(action == "LIST_BTN_ALL_ON");
        app.dlg_configurador_listados_obra().regenerar_previsualizacion(
            app.obra(), &app.last_solver_summary(), &app.last_design_summary(),
            &app.last_baseplates(), &app.last_connections(), &app.last_foundation_model());
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "LIST_EXP_PDF")  { app.confirm_configurador_listados_obra_dialog(io::FormatoExportacionListado::PDF); RefreshAllWindows(ctx); return; }
    if (action == "LIST_EXP_DOCX") { app.confirm_configurador_listados_obra_dialog(io::FormatoExportacionListado::DOCX_XML); RefreshAllWindows(ctx); return; }
    if (action == "LIST_EXP_RTF")  { app.confirm_configurador_listados_obra_dialog(io::FormatoExportacionListado::RTF); RefreshAllWindows(ctx); return; }
    if (action == "LIST_EXP_HTML") { app.confirm_configurador_listados_obra_dialog(io::FormatoExportacionListado::HTML); RefreshAllWindows(ctx); return; }
    if (action == "LIST_EXP_TXT")  { app.confirm_configurador_listados_obra_dialog(io::FormatoExportacionListado::TXT); RefreshAllWindows(ctx); return; }
    if (action == "LIST_EXP_CSV")  { app.confirm_configurador_listados_obra_dialog(io::FormatoExportacionListado::CSV); RefreshAllWindows(ctx); return; }

    // Fase 20 (A-055, A-056, A-057): Acciones de Diafragmas y Ligaduras, Comprobación Detallada por Barra y BIMserver.center
    if (action == "DIAFLIG_TAB_0") { app.dlg_diafragmas_y_ligaduras().set_active_tab_index(0); RefreshAllWindows(ctx); return; }
    if (action == "DIAFLIG_TAB_1") { app.dlg_diafragmas_y_ligaduras().set_active_tab_index(1); RefreshAllWindows(ctx); return; }
    if (action.rfind("DIAF_SEL_", 0) == 0) {
        const std::size_t idx = static_cast<std::size_t>(std::stoul(action.substr(9)));
        app.dlg_diafragmas_y_ligaduras().set_selected_diafragma_index(app.obra(), idx);
        RefreshAllWindows(ctx);
        return;
    }
    if (action.rfind("LIG_SEL_", 0) == 0) {
        const std::size_t idx = static_cast<std::size_t>(std::stoul(action.substr(8)));
        app.dlg_diafragmas_y_ligaduras().set_selected_ligadura_index(app.obra(), idx);
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "DIAF_BTN_GEN_AUTO") { app.push_obra_undo_snapshot("Generar diafragmas por niveles"); app.dlg_diafragmas_y_ligaduras().generar_automaticamente_por_niveles(app.obra_mut()); RefreshAllWindows(ctx); return; }
    if (action == "DIAF_BTN_CREATE")   { app.push_obra_undo_snapshot("Crear diafragma rígido"); app.dlg_diafragmas_y_ligaduras().crear_diafragma_a_cota_z(app.obra_mut(), app.dlg_diafragmas_y_ligaduras().nombre_diafragma(), app.dlg_diafragmas_y_ligaduras().cota_z_diafragma_m()); RefreshAllWindows(ctx); return; }
    if (action == "DIAF_BTN_CALC_CM")  { app.dlg_diafragmas_y_ligaduras().consultar_centro_masas_y_rigidez(app.obra()); RefreshAllWindows(ctx); return; }
    if (action == "DIAF_BTN_DELETE")   { app.push_obra_undo_snapshot("Eliminar diafragma rígido"); app.dlg_diafragmas_y_ligaduras().eliminar_diafragma_seleccionado(app.obra_mut()); RefreshAllWindows(ctx); return; }
    if (action == "LIG_CHK_DX")        { app.dlg_diafragmas_y_ligaduras().set_ligar_dx(!app.dlg_diafragmas_y_ligaduras().ligar_dx()); RefreshAllWindows(ctx); return; }
    if (action == "LIG_CHK_DY")        { app.dlg_diafragmas_y_ligaduras().set_ligar_dy(!app.dlg_diafragmas_y_ligaduras().ligar_dy()); RefreshAllWindows(ctx); return; }
    if (action == "LIG_CHK_DZ")        { app.dlg_diafragmas_y_ligaduras().set_ligar_dz(!app.dlg_diafragmas_y_ligaduras().ligar_dz()); RefreshAllWindows(ctx); return; }
    if (action == "LIG_BTN_CREATE")    { app.push_obra_undo_snapshot("Crear ligadura de nudos"); app.dlg_diafragmas_y_ligaduras().crear_ligadura_desplazamiento(app.obra_mut()); RefreshAllWindows(ctx); return; }
    if (action == "LIG_BTN_DELETE")    { app.push_obra_undo_snapshot("Eliminar ligadura de nudos"); app.dlg_diafragmas_y_ligaduras().borrar_ligadura_seleccionada(app.obra_mut()); RefreshAllWindows(ctx); return; }

    if (action == "CMPBAR_PREV_BAR")   { app.dlg_comprobacion_barra_detallada().barra_anterior(app.obra_mut(), app.last_solver_summary()); RefreshAllWindows(ctx); return; }
    if (action == "CMPBAR_NEXT_BAR")   { app.dlg_comprobacion_barra_detallada().barra_siguiente(app.obra_mut(), app.last_solver_summary()); RefreshAllWindows(ctx); return; }
    if (action == "CMPBAR_SORT_PESO")  { app.dlg_comprobacion_barra_detallada().ordenar_tabla_serie(DialogoComprobacionBarraDetallada::CriterioOrdenTablaSerie::PorPeso); RefreshAllWindows(ctx); return; }
    if (action == "CMPBAR_SORT_APROV") { app.dlg_comprobacion_barra_detallada().ordenar_tabla_serie(DialogoComprobacionBarraDetallada::CriterioOrdenTablaSerie::PorAprovechamiento); RefreshAllWindows(ctx); return; }
    if (action.rfind("CMPBAR_SEL_SERIE_", 0) == 0) {
        const std::size_t idx = static_cast<std::size_t>(std::stoul(action.substr(17)));
        app.dlg_comprobacion_barra_detallada().set_selected_perfil_serie_index(idx);
        RefreshAllWindows(ctx);
        return;
    }
    if (action.rfind("CMPBAR_SEL_ART_", 0) == 0) {
        const std::size_t idx = static_cast<std::size_t>(std::stoul(action.substr(15)));
        app.dlg_comprobacion_barra_detallada().set_selected_articulo_index(idx);
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "CMPBAR_CHK_AGRUP")  { app.dlg_comprobacion_barra_detallada().set_aplicar_a_agrupacion(!app.dlg_comprobacion_barra_detallada().aplicar_a_agrupacion()); RefreshAllWindows(ctx); return; }
    if (action == "CMPBAR_BTN_ASSIGN_SEL") {
        app.push_obra_undo_snapshot("Asignar perfil de serie a barra");
        app.dlg_comprobacion_barra_detallada().asignar_perfil_a_barra_o_agrupacion(app.obra_mut(), app.last_solver_summary());
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "CMPBAR_BTN_ASSIGN_OPT") {
        app.push_obra_undo_snapshot("Asignar perfil óptimo a barra");
        app.dlg_comprobacion_barra_detallada().asignar_perfil_optimo_serie(app.obra_mut(), app.last_solver_summary());
        RefreshAllWindows(ctx);
        return;
    }

    if (action == "BIM_BTN_NEW_PROJ")    { app.dlg_bim_server_center().crear_nuevo_proyecto_bim("BIM_PRJ_" + app.obra().datos_generales().clave, app.obra().datos_generales().descripcion); RefreshAllWindows(ctx); return; }
    if (action == "BIM_BTN_VINCULAR")    { app.dlg_bim_server_center().vincular_modelo_iniciador_ifc(app.obra_mut(), app.dlg_bim_server_center().ruta_ifc_iniciador()); RefreshAllWindows(ctx); return; }
    if (action == "BIM_BTN_DESVINCULAR") { app.dlg_bim_server_center().desvincular_proyecto_bim(); RefreshAllWindows(ctx); return; }
    if (action == "BIM_BTN_ACTUALIZAR")  { app.dlg_bim_server_center().consultar_y_sincronizar_aportaciones(app.obra_mut()); RefreshAllWindows(ctx); return; }
    if (action == "BIM_CHK_IFC4") {
        const auto next_ifc = (app.dlg_bim_server_center().version_esquema_ifc() == io::VersionEsquemaIfc::IFC4_ADD2_TC1)
                                  ? io::VersionEsquemaIfc::IFC2x3_TC1
                                  : io::VersionEsquemaIfc::IFC4_ADD2_TC1;
        app.dlg_bim_server_center().set_version_esquema_ifc(next_ifc);
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "BIM_CHK_GLTF") { app.dlg_bim_server_center().set_incluir_modelo_3d_gltf(!app.dlg_bim_server_center().incluir_modelo_3d_gltf()); RefreshAllWindows(ctx); return; }
    if (action == "BIM_CHK_PDF")  { app.dlg_bim_server_center().set_incluir_memoria_calculo_pdf(!app.dlg_bim_server_center().incluir_memoria_calculo_pdf()); RefreshAllWindows(ctx); return; }
    if (action == "BIM_BTN_EXPORTAR") {
        app.confirm_bim_server_center_dialog(true);
        RefreshAllWindows(ctx);
        return;
    }

    // Fase 21 (A-058, A-059, A-060): Acciones de Hipótesis/Combinaciones, Plantillas DXF/Escalas de Cargas y Análisis Modal/Pandeo Global
    if (action == "HIPCMB_TAB_0") { app.dlg_hipotesis_y_combinaciones().set_active_tab_index(0); RefreshAllWindows(ctx); return; }
    if (action == "HIPCMB_TAB_1") { app.dlg_hipotesis_y_combinaciones().set_active_tab_index(1); RefreshAllWindows(ctx); return; }
    if (action.rfind("HIPCMB_SEL_HIP_", 0) == 0) {
        const std::size_t idx = static_cast<std::size_t>(std::stoul(action.substr(15)));
        app.dlg_hipotesis_y_combinaciones().set_selected_hipotesis_index(idx);
        RefreshAllWindows(ctx);
        return;
    }
    if (action.rfind("HIPCMB_SEL_CMB_", 0) == 0) {
        const std::size_t idx = static_cast<std::size_t>(std::stoul(action.substr(15)));
        app.dlg_hipotesis_y_combinaciones().set_selected_combinacion_index(idx);
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "HIPCMB_ADD_Q") { app.push_obra_undo_snapshot("Añadir hipótesis Sobrecarga"); app.dlg_hipotesis_y_combinaciones().crear_hipotesis_adicional(app.obra_mut(), "Q_Uso", "Sobrecarga de uso adicional", codes::NaturalezaHipotesis::SobrecargaUso, app.dlg_hipotesis_y_combinaciones().borrador_disposicion()); RefreshAllWindows(ctx); return; }
    if (action == "HIPCMB_ADD_V") { app.push_obra_undo_snapshot("Añadir hipótesis Viento"); app.dlg_hipotesis_y_combinaciones().crear_hipotesis_adicional(app.obra_mut(), "V_Adic", "Viento adicional", codes::NaturalezaHipotesis::Viento, codes::DisposicionHipotesis::Incompatible, codes::CodigoCategoriaUso::G1_CubiertaConservacion, 1); RefreshAllWindows(ctx); return; }
    if (action == "HIPCMB_ADD_N") { app.push_obra_undo_snapshot("Añadir hipótesis Nieve"); app.dlg_hipotesis_y_combinaciones().crear_hipotesis_adicional(app.obra_mut(), "N_Adic", "Nieve adicional", codes::NaturalezaHipotesis::Nieve, codes::DisposicionHipotesis::Compatible); RefreshAllWindows(ctx); return; }
    if (action == "HIPCMB_ADD_S") { app.push_obra_undo_snapshot("Añadir hipótesis Sismo"); app.dlg_hipotesis_y_combinaciones().crear_hipotesis_adicional(app.obra_mut(), "S_Din", "Sismo dinámico", codes::NaturalezaHipotesis::Sismo, codes::DisposicionHipotesis::Incompatible, codes::CodigoCategoriaUso::G1_CubiertaConservacion, 2); RefreshAllWindows(ctx); return; }
    if (action == "HIPCMB_ADD_T") { app.push_obra_undo_snapshot("Añadir hipótesis Temperatura"); app.dlg_hipotesis_y_combinaciones().crear_hipotesis_adicional(app.obra_mut(), "T_Term", "Temperatura uniforme", codes::NaturalezaHipotesis::Temperatura, codes::DisposicionHipotesis::Compatible); RefreshAllWindows(ctx); return; }
    if (action == "HIPCMB_ADD_A") { app.push_obra_undo_snapshot("Añadir hipótesis Accidental"); app.dlg_hipotesis_y_combinaciones().crear_hipotesis_adicional(app.obra_mut(), "A_Acc", "Acción accidental", codes::NaturalezaHipotesis::Accidental, codes::DisposicionHipotesis::Incompatible, codes::CodigoCategoriaUso::G1_CubiertaConservacion, 3); RefreshAllWindows(ctx); return; }
    if (action == "HIPCMB_DISP_SIM")  { app.dlg_hipotesis_y_combinaciones().set_borrador_disposicion(codes::DisposicionHipotesis::Simultanea); app.dlg_hipotesis_y_combinaciones().editar_hipotesis_seleccionada(app.obra_mut()); RefreshAllWindows(ctx); return; }
    if (action == "HIPCMB_DISP_COMP") { app.dlg_hipotesis_y_combinaciones().set_borrador_disposicion(codes::DisposicionHipotesis::Compatible); app.dlg_hipotesis_y_combinaciones().editar_hipotesis_seleccionada(app.obra_mut()); RefreshAllWindows(ctx); return; }
    if (action == "HIPCMB_DISP_INC")  { app.dlg_hipotesis_y_combinaciones().set_borrador_disposicion(codes::DisposicionHipotesis::Incompatible); app.dlg_hipotesis_y_combinaciones().editar_hipotesis_seleccionada(app.obra_mut()); RefreshAllWindows(ctx); return; }
    if (action == "HIPCMB_DEL_HIP")   { app.push_obra_undo_snapshot("Eliminar hipótesis adicional"); app.dlg_hipotesis_y_combinaciones().eliminar_hipotesis_seleccionada(app.obra_mut()); RefreshAllWindows(ctx); return; }
    if (action == "HIPCMB_FILT_ALL")    { app.dlg_hipotesis_y_combinaciones().set_filtro_situacion(false); RefreshAllWindows(ctx); return; }
    if (action == "HIPCMB_FILT_ELU")    { app.dlg_hipotesis_y_combinaciones().set_filtro_situacion(true, codes::SituacionProyecto::ELU_PersistenteTransitoria); RefreshAllWindows(ctx); return; }
    if (action == "HIPCMB_FILT_SIS")    { app.dlg_hipotesis_y_combinaciones().set_filtro_situacion(true, codes::SituacionProyecto::ELU_Sismica); RefreshAllWindows(ctx); return; }
    if (action == "HIPCMB_FILT_FUE")    { app.dlg_hipotesis_y_combinaciones().set_filtro_situacion(true, codes::SituacionProyecto::ELU_Incendio); RefreshAllWindows(ctx); return; }
    if (action == "HIPCMB_FILT_ELS_C")  { app.dlg_hipotesis_y_combinaciones().set_filtro_situacion(true, codes::SituacionProyecto::ELS_Caracteristica); RefreshAllWindows(ctx); return; }
    if (action == "HIPCMB_FILT_ELS_QP") { app.dlg_hipotesis_y_combinaciones().set_filtro_situacion(true, codes::SituacionProyecto::ELS_Cuasipermanente); RefreshAllWindows(ctx); return; }
    if (action == "HIPCMB_REGEN")       { app.dlg_hipotesis_y_combinaciones().regenerar_combinaciones(); RefreshAllWindows(ctx); return; }

    if (action == "DXFCAR_TAB_0") { app.dlg_plantillas_dxf_y_escalas_cargas().set_active_tab_index(0); RefreshAllWindows(ctx); return; }
    if (action == "DXFCAR_TAB_1") { app.dlg_plantillas_dxf_y_escalas_cargas().set_active_tab_index(1); RefreshAllWindows(ctx); return; }
    if (action.rfind("DXFCAR_SEL_PLT_", 0) == 0) {
        const std::size_t idx = static_cast<std::size_t>(std::stoul(action.substr(15)));
        app.dlg_plantillas_dxf_y_escalas_cargas().set_selected_plantilla_index(idx);
        RefreshAllWindows(ctx);
        return;
    }
    if (action.rfind("DXFCAR_TOGGLE_LYR_", 0) == 0) {
        const std::size_t lidx = static_cast<std::size_t>(std::stoul(action.substr(18)));
        app.dlg_plantillas_dxf_y_escalas_cargas().toggle_visibilidad_capa_plantilla_seleccionada(lidx);
        app.dlg_plantillas_dxf_y_escalas_cargas().reconstruir_dxf_template_compuesto(app.dxf_template());
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "DXFCAR_CHK_SNAP") {
        app.dlg_plantillas_dxf_y_escalas_cargas().set_captura_snap_plantilla_dxf(
            !app.dlg_plantillas_dxf_y_escalas_cargas().captura_snap_plantilla_dxf(),
            &app.dxf_template(), &app.snap_engine().config());
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "DXFCAR_BTN_ADD_DXF") {
        app.dlg_plantillas_dxf_y_escalas_cargas().importar_plantilla_dxf("Plantilla Cubierta +6.00 m", "Cubierta_Referencia.dxf", 6.0);
        app.dlg_plantillas_dxf_y_escalas_cargas().reconstruir_dxf_template_compuesto(app.dxf_template());
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "DXFCAR_BTN_Z_UP") {
        const auto& plts = app.dlg_plantillas_dxf_y_escalas_cargas().plantillas();
        const std::size_t sidx = app.dlg_plantillas_dxf_y_escalas_cargas().selected_plantilla_index();
        if (sidx < plts.size()) {
            const auto& p = plts[sidx];
            app.dlg_plantillas_dxf_y_escalas_cargas().set_transformacion_plantilla(
                p.id, p.cota_z_elevacion_m + 3.0, p.desplazamiento_dx_m, p.desplazamiento_dy_m, p.factor_escala, p.rotacion_planta_deg);
            app.dlg_plantillas_dxf_y_escalas_cargas().reconstruir_dxf_template_compuesto(app.dxf_template());
        }
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "DXFCAR_BTN_DEL_DXF") {
        app.dlg_plantillas_dxf_y_escalas_cargas().eliminar_plantilla_seleccionada();
        app.dlg_plantillas_dxf_y_escalas_cargas().reconstruir_dxf_template_compuesto(app.dxf_template());
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "DXFCAR_NEXT_HIP") { app.dlg_plantillas_dxf_y_escalas_cargas().ciclar_siguiente_hipotesis_vista(app.obra_mut()); RefreshAllWindows(ctx); return; }
    if (action == "DXFCAR_CHK_VIS") {
        const bool next_v = !app.dlg_plantillas_dxf_y_escalas_cargas().config_visualizacion_cargas().mostrar_cargas_visibles;
        app.dlg_plantillas_dxf_y_escalas_cargas().set_cargas_visibles_en_vista(app.obra_mut(), next_v);
        ctx->show_loads_3d = next_v;
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "DXFCAR_CHK_VALS") {
        const bool next_v = !app.dlg_plantillas_dxf_y_escalas_cargas().config_visualizacion_cargas().mostrar_valores_numericos;
        app.dlg_plantillas_dxf_y_escalas_cargas().set_mostrar_valores_numericos(app.obra_mut(), next_v);
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "DXFCAR_FLT_PUNT") { auto& f = app.dlg_plantillas_dxf_y_escalas_cargas().filtro_tipos_carga_mut(); f.mostrar_cargas_puntuales_nudos = !f.mostrar_cargas_puntuales_nudos; RefreshAllWindows(ctx); return; }
    if (action == "DXFCAR_FLT_LIN")  { auto& f = app.dlg_plantillas_dxf_y_escalas_cargas().filtro_tipos_carga_mut(); f.mostrar_cargas_lineales_barras = !f.mostrar_cargas_lineales_barras; RefreshAllWindows(ctx); return; }
    if (action == "DXFCAR_FLT_SUP")  { auto& f = app.dlg_plantillas_dxf_y_escalas_cargas().filtro_tipos_carga_mut(); f.mostrar_cargas_superficiales_panyos = !f.mostrar_cargas_superficiales_panyos; RefreshAllWindows(ctx); return; }
    if (action == "DXFCAR_FLT_LAM")  { auto& f = app.dlg_plantillas_dxf_y_escalas_cargas().filtro_tipos_carga_mut(); f.mostrar_cargas_laminas = !f.mostrar_cargas_laminas; RefreshAllWindows(ctx); return; }
    if (action == "DXFCAR_FLT_TERM") { auto& f = app.dlg_plantillas_dxf_y_escalas_cargas().filtro_tipos_carga_mut(); f.mostrar_cargas_termicas = !f.mostrar_cargas_termicas; RefreshAllWindows(ctx); return; }
    if (action == "DXFCAR_ESC_UP") {
        const auto& v = app.dlg_plantillas_dxf_y_escalas_cargas().config_visualizacion_cargas();
        app.dlg_plantillas_dxf_y_escalas_cargas().set_escalas_visuales_cargas(
            app.obra_mut(), v.escala_cargas_puntuales * 1.5, v.escala_cargas_lineales * 1.5,
            v.escala_cargas_superficiales * 1.5, v.escala_cargas_termicas * 1.5);
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "DXFCAR_ESC_RST") {
        app.dlg_plantillas_dxf_y_escalas_cargas().set_escalas_visuales_cargas(app.obra_mut(), 1.0, 1.0, 1.0, 1.0);
        RefreshAllWindows(ctx);
        return;
    }

    if (action == "MODPAN_TAB_0") { app.dlg_analisis_modal_y_pandeo_global().set_active_tab_index(0); RefreshAllWindows(ctx); return; }
    if (action == "MODPAN_TAB_1") { app.dlg_analisis_modal_y_pandeo_global().set_active_tab_index(1); RefreshAllWindows(ctx); return; }
    if (action == "MODPAN_BTN_CQC") {
        app.dlg_analisis_modal_y_pandeo_global().set_metodo_combinacion_modal(solver::MetodoCombinacionModal::CQC);
        app.dlg_analisis_modal_y_pandeo_global().ejecutar_analisis_modal_espectral(app.obra(), const_cast<solver::SolverSummary&>(app.last_solver_summary()));
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "MODPAN_BTN_SRSS") {
        app.dlg_analisis_modal_y_pandeo_global().set_metodo_combinacion_modal(solver::MetodoCombinacionModal::SRSS);
        app.dlg_analisis_modal_y_pandeo_global().ejecutar_analisis_modal_espectral(app.obra(), const_cast<solver::SolverSummary&>(app.last_solver_summary()));
        RefreshAllWindows(ctx);
        return;
    }
    if (action.rfind("MODPAN_SEL_VIB_", 0) == 0) {
        const std::size_t idx = static_cast<std::size_t>(std::stoul(action.substr(15)));
        app.dlg_analisis_modal_y_pandeo_global().set_selected_modo_vibracion_index(idx);
        RefreshAllWindows(ctx);
        return;
    }
    if (action.rfind("MODPAN_SEL_PAN_", 0) == 0) {
        const std::size_t idx = static_cast<std::size_t>(std::stoul(action.substr(15)));
        app.dlg_analisis_modal_y_pandeo_global().set_selected_modo_pandeo_index(idx);
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "MODPAN_VIEW_VIB_3D") {
        app.confirm_analisis_modal_y_pandeo_global_dialog();
        ctx->show_deformed_3d = true;
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "MODPAN_VIEW_PAN_3D") {
        app.dlg_analisis_modal_y_pandeo_global().set_active_tab_index(1);
        app.confirm_analisis_modal_y_pandeo_global_dialog();
        ctx->show_deformed_3d = true;
        RefreshAllWindows(ctx);
        return;
    }

    // Acciones interactivas de Fase 22 (A-061, A-062, A-063)
    if (action == "ANLPAN_TAB_0") { app.dlg_analisis_no_lineal_y_pandeo_barras().set_active_tab_index(0); RefreshAllWindows(ctx); return; }
    if (action == "ANLPAN_TAB_1") { app.dlg_analisis_no_lineal_y_pandeo_barras().set_active_tab_index(1); RefreshAllWindows(ctx); return; }
    if (action == "ANLPAN_TAB_2") { app.dlg_analisis_no_lineal_y_pandeo_barras().set_active_tab_index(2); RefreshAllWindows(ctx); return; }
    if (action == "ANLPAN_BTN_SELALL") {
        app.dlg_analisis_no_lineal_y_pandeo_barras().activar_todas_las_combinaciones(true);
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "ANLPAN_BTN_CLEARALL") {
        app.dlg_analisis_no_lineal_y_pandeo_barras().activar_todas_las_combinaciones(false);
        RefreshAllWindows(ctx);
        return;
    }
    if (action.rfind("ANLPAN_TOG_CMB_", 0) == 0) {
        const std::size_t idx = static_cast<std::size_t>(std::stoul(action.substr(15)));
        auto& d = app.dlg_analisis_no_lineal_y_pandeo_barras();
        d.set_selected_combinacion_index(idx);
        d.toggle_combinacion_activa(idx);
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "ANLPAN_RUN_ANL") {
        app.dlg_analisis_no_lineal_y_pandeo_barras().ejecutar_calculo_no_lineal_en_vivo(
            app.obra(), const_cast<solver::SolverSummary&>(app.last_solver_summary()));
        RefreshAllWindows(ctx);
        return;
    }
    if (action.rfind("ANLPAN_SEL_GRP_", 0) == 0) {
        const std::size_t idx = static_cast<std::size_t>(std::stoul(action.substr(15)));
        app.dlg_analisis_no_lineal_y_pandeo_barras().set_selected_grupo_pandeo_index(idx);
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "ANLPAN_ADD_GRP") {
        auto& d = app.dlg_analisis_no_lineal_y_pandeo_barras();
        const auto sel_bars = app.selected_entity_ids(cad::EntityKind::Barra);
        d.crear_grupo_analisis_pandeo(app.obra(), "Grupo pandeo " + std::to_string(d.grupos_pandeo().size() + 1), sel_bars, 4);
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "ANLPAN_DEL_GRP") {
        app.dlg_analisis_no_lineal_y_pandeo_barras().eliminar_grupo_pandeo_seleccionado();
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "ANLPAN_RUN_GRP") {
        app.dlg_analisis_no_lineal_y_pandeo_barras().ejecutar_pandeo_grupo_seleccionado(
            app.obra(), const_cast<solver::SolverSummary&>(app.last_solver_summary()));
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "ANLPAN_CHK_SWAY_XY") {
        auto& d = app.dlg_analisis_no_lineal_y_pandeo_barras();
        d.set_estructura_traslacional_xy(app.obra(), !d.estructura_traslacional_xy());
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "ANLPAN_CHK_SWAY_XZ") {
        auto& d = app.dlg_analisis_no_lineal_y_pandeo_barras();
        d.set_estructura_traslacional_xz(app.obra(), !d.estructura_traslacional_xz());
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "ANLPAN_CHK_ONLY_SEL") {
        auto& d = app.dlg_analisis_no_lineal_y_pandeo_barras();
        d.set_aplicar_solo_a_seleccion(!d.aplicar_solo_a_seleccion());
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "ANLPAN_RECALC_WOOD") {
        app.dlg_analisis_no_lineal_y_pandeo_barras().recalcular_tabla_comparativa_betas(app.obra());
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "ANLPAN_APPLY_BETAS") {
        auto& d = app.dlg_analisis_no_lineal_y_pandeo_barras();
        const auto sel_bars = app.selected_entity_ids(cad::EntityKind::Barra);
        if (!sel_bars.empty()) d.set_barras_seleccionadas_ids(sel_bars);
        d.aplicar_coeficientes_beta_a_obra(app.obra_mut(), d.aplicar_solo_a_seleccion());
        RefreshAllWindows(ctx);
        return;
    }

    if (action == "VISINC_TAB_0") { app.dlg_visor_incidencias_y_empresillado().set_active_tab_index(0); RefreshAllWindows(ctx); return; }
    if (action == "VISINC_TAB_1") { app.dlg_visor_incidencias_y_empresillado().set_active_tab_index(1); RefreshAllWindows(ctx); return; }
    if (action == "VISINC_FLT_ALL") { app.dlg_visor_incidencias_y_empresillado().set_filtro_subsistema(SubsistemaIncidenciaCalculo::Todos); RefreshAllWindows(ctx); return; }
    if (action == "VISINC_FLT_BAR") { app.dlg_visor_incidencias_y_empresillado().set_filtro_subsistema(SubsistemaIncidenciaCalculo::BarrasEluElsFuego); RefreshAllWindows(ctx); return; }
    if (action == "VISINC_FLT_HA")  { app.dlg_visor_incidencias_y_empresillado().set_filtro_subsistema(SubsistemaIncidenciaCalculo::PilaresYVigasHormigon); RefreshAllWindows(ctx); return; }
    if (action == "VISINC_FLT_UNI") { app.dlg_visor_incidencias_y_empresillado().set_filtro_subsistema(SubsistemaIncidenciaCalculo::UnionesYPlacasAnclaje); RefreshAllWindows(ctx); return; }
    if (action == "VISINC_FLT_CIM") { app.dlg_visor_incidencias_y_empresillado().set_filtro_subsistema(SubsistemaIncidenciaCalculo::Cimentacion); RefreshAllWindows(ctx); return; }
    if (action == "VISINC_CHK_ERRS") {
        auto& d = app.dlg_visor_incidencias_y_empresillado();
        const auto next_sev = (d.filtro_severidad() == SeveridadIncidenciaCalculo::ErrorNoCumple)
            ? SeveridadIncidenciaCalculo::Todas
            : SeveridadIncidenciaCalculo::ErrorNoCumple;
        d.set_filtro_severidad(next_sev);
        RefreshAllWindows(ctx);
        return;
    }
    if (action.rfind("VISINC_SEL_", 0) == 0) {
        const std::size_t idx = static_cast<std::size_t>(std::stoul(action.substr(11)));
        app.dlg_visor_incidencias_y_empresillado().set_selected_incidencia_index(idx);
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "VISINC_BTN_FOCUS3D") { app.focus_selected_incident_in_3d(); RefreshAllWindows(ctx); return; }
    if (action == "VISINC_BTN_JUMP")    { app.jump_to_selected_incident_check_dialog(); RefreshAllWindows(ctx); return; }
    if (action == "VISINC_BTN_AUTORESIZE") { app.redimensionar_incidencias_con_fallo(); RefreshAllWindows(ctx); return; }
    if (action == "VISINC_EMP_PREV" || action == "VISINC_EMP_NEXT") {
        const auto& barras = app.obra().estructura().barras;
        if (!barras.empty()) {
            auto& d = app.dlg_visor_incidencias_y_empresillado();
            std::size_t pos = 0;
            for (std::size_t i = 0; i < barras.size(); ++i) {
                if (barras[i].id == d.barra_empresillado_id()) { pos = i; break; }
            }
            pos = (action == "VISINC_EMP_NEXT") ? ((pos + 1) % barras.size()) : ((pos + barras.size() - 1) % barras.size());
            d.seleccionar_barra_empresillado(app.obra(), app.last_solver_summary(), barras[pos].id);
        }
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "VISINC_EMP_M_DEC" || action == "VISINC_EMP_M_INC") {
        auto& d = app.dlg_visor_incidencias_y_empresillado();
        const std::uint32_t m_new = (action == "VISINC_EMP_M_INC")
            ? (d.num_tramos_presillas() + 1u)
            : std::max<std::uint32_t>(3u, d.num_tramos_presillas() - 1u);
        d.set_num_tramos_presillas(m_new);
        d.comprobar_empresillado_en_vivo(app.obra(), app.last_solver_summary());
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "VISINC_EMP_TP_INC") {
        auto& d = app.dlg_visor_incidencias_y_empresillado();
        d.set_dimensiones_presilla_mm(
            d.dimensiones_presilla_bp_mm(), d.dimensiones_presilla_hp_mm(), d.dimensiones_presilla_tp_mm() + 2.0);
        d.comprobar_empresillado_en_vivo(app.obra(), app.last_solver_summary());
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "VISINC_EMP_AW_INC") {
        auto& d = app.dlg_visor_incidencias_y_empresillado();
        d.set_garganta_soldadura_presilla_mm(d.garganta_soldadura_presilla_mm() + 1.0);
        d.comprobar_empresillado_en_vivo(app.obra(), app.last_solver_summary());
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "VISINC_EMP_OPTIMO") {
        app.dlg_visor_incidencias_y_empresillado().dimensionar_empresillado_optimo(app.obra(), app.last_solver_summary());
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "VISINC_EMP_APPLY") {
        app.dlg_visor_incidencias_y_empresillado().aplicar_empresillado_a_obra(app.obra_mut());
        RefreshAllWindows(ctx);
        return;
    }

    if (action == "UNIENC_TAB_0") { app.dlg_opciones_uniones_y_encepados_pilotes().set_active_tab_index(0); RefreshAllWindows(ctx); return; }
    if (action == "UNIENC_TAB_1") { app.dlg_opciones_uniones_y_encepados_pilotes().set_active_tab_index(1); RefreshAllWindows(ctx); return; }
    if (action == "UNIENC_CHK_ATORN") { auto& op = app.dlg_opciones_uniones_y_encepados_pilotes().opciones_uniones_mut(); op.preferir_uniones_atornilladas = !op.preferir_uniones_atornilladas; RefreshAllWindows(ctx); return; }
    if (action == "UNIENC_CHK_PRET")  { auto& op = app.dlg_opciones_uniones_y_encepados_pilotes().opciones_uniones_mut(); op.emplear_tornillos_pretensados = !op.emplear_tornillos_pretensados; RefreshAllWindows(ctx); return; }
    if (action == "UNIENC_CHK_SJ")    { auto& op = app.dlg_opciones_uniones_y_encepados_pilotes().opciones_uniones_mut(); op.transferir_automaticamente_rigideces_sj_al_modelo = !op.transferir_automaticamente_rigideces_sj_al_modelo; RefreshAllWindows(ctx); return; }
    if (action == "UNIENC_CHK_RIG")   { auto& op = app.dlg_opciones_uniones_y_encepados_pilotes().opciones_uniones_mut(); op.disponer_rigidizadores_alma_pilar = !op.disponer_rigidizadores_alma_pilar; RefreshAllWindows(ctx); return; }
    if (action == "UNIENC_CHK_CART")  { auto& op = app.dlg_opciones_uniones_y_encepados_pilotes().opciones_uniones_mut(); op.disponer_cartelas_en_alero_y_cumbrera = !op.disponer_cartelas_en_alero_y_cumbrera; RefreshAllWindows(ctx); return; }
    if (action == "UNIENC_CYC_BOLT") {
        auto& op = app.dlg_opciones_uniones_y_encepados_pilotes().opciones_uniones_mut();
        if (op.diametro_defecto_ordinarios == "M16") op.diametro_defecto_ordinarios = "M20";
        else if (op.diametro_defecto_ordinarios == "M20") op.diametro_defecto_ordinarios = "M24";
        else op.diametro_defecto_ordinarios = "M16";
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "UNIENC_BTN_REGEN") {
        app.dlg_opciones_uniones_y_encepados_pilotes().regenerar_y_aplicar_opciones_uniones(
            app.obra_mut(), app.last_solver_summary(), const_cast<std::vector<connections::UnionEstructural3d>&>(app.last_connections()));
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "UNIENC_BTN_GROUP") {
        app.dlg_opciones_uniones_y_encepados_pilotes().agrupar_uniones_por_tipologia(
            const_cast<std::vector<connections::UnionEstructural3d>&>(app.last_connections()));
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "UNIENC_BTN_UNGROUP") {
        app.dlg_opciones_uniones_y_encepados_pilotes().desagrupar_todas_las_uniones(
            const_cast<std::vector<connections::UnionEstructural3d>&>(app.last_connections()));
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "UNIENC_CHK_FAILS") {
        auto& d = app.dlg_opciones_uniones_y_encepados_pilotes();
        d.set_filtrar_solo_no_cumplen(!d.filtrar_solo_no_cumplen());
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "UNIENC_CYC_TIP") {
        auto& d = app.dlg_opciones_uniones_y_encepados_pilotes();
        if (!d.filtro_tipologia_activo()) {
            d.set_filtro_tipologia(true, connections::TipologiaUnionEstructural::PilarVigaChapaFrontalAtornillada);
        } else if (d.tipologia_buscada() == connections::TipologiaUnionEstructural::PilarVigaChapaFrontalAtornillada) {
            d.set_filtro_tipologia(true, connections::TipologiaUnionEstructural::CumbreraNaveChapaFrontalAtornillada);
        } else if (d.tipologia_buscada() == connections::TipologiaUnionEstructural::CumbreraNaveChapaFrontalAtornillada) {
            d.set_filtro_tipologia(true, connections::TipologiaUnionEstructural::PilarVigaDintelSoldada);
        } else {
            d.set_filtro_tipologia(false);
        }
        RefreshAllWindows(ctx);
        return;
    }
    if (action.rfind("UNIENC_SEL_UNI_", 0) == 0) {
        const std::size_t idx = static_cast<std::size_t>(std::stoul(action.substr(15)));
        app.dlg_opciones_uniones_y_encepados_pilotes().set_selected_union_busqueda_index(idx);
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "UNIENC_ENC_PREV" || action == "UNIENC_ENC_NEXT") {
        auto& d = app.dlg_opciones_uniones_y_encepados_pilotes();
        const auto& fm = app.last_foundation_model();
        if (!fm.encepados.empty()) {
            const std::size_t n = fm.encepados.size();
            const std::size_t next_i = (action == "UNIENC_ENC_NEXT")
                ? ((d.encepado_activo_index() + 1) % n)
                : ((d.encepado_activo_index() + n - 1) % n);
            d.seleccionar_encepado_index(app.obra(), fm, next_i);
        }
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "UNIENC_PIL_DEC" || action == "UNIENC_PIL_INC") {
        auto& d = app.dlg_opciones_uniones_y_encepados_pilotes();
        const auto& cat = d.encepado_borrador().pilote_catalogo;
        const std::uint32_t cur = std::max<std::uint32_t>(1u, static_cast<std::uint32_t>(d.encepado_borrador().pilotes.size()));
        const std::uint32_t next_np = (action == "UNIENC_PIL_INC") ? std::min<std::uint32_t>(9u, cur + 1u)
                                                                   : std::max<std::uint32_t>(1u, cur - 1u);
        d.configurar_grupo_pilotes_o_micropilotes(
            app.obra(), next_np, cat.forma, cat.diametro_o_lado_m,
            cat.separacion_minima_m, cat.capacidad_portante_persistente_kn, cat.espesor_camisa_mm);
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "UNIENC_CYC_FORMA") {
        auto& d = app.dlg_opciones_uniones_y_encepados_pilotes();
        const auto& cat = d.encepado_borrador().pilote_catalogo;
        const std::uint32_t cur = std::max<std::uint32_t>(1u, static_cast<std::uint32_t>(d.encepado_borrador().pilotes.size()));
        if (cat.forma == foundation::FormaPilote::CircularInSitu) {
            d.configurar_grupo_pilotes_o_micropilotes(app.obra(), cur, foundation::FormaPilote::CuadradoPrefabricado, 0.35, 1.05, 620.0, 0.0);
        } else if (cat.forma == foundation::FormaPilote::CuadradoPrefabricado) {
            d.configurar_grupo_pilotes_o_micropilotes(app.obra(), cur, foundation::FormaPilote::MicropiloteTubular, 0.20, 0.70, 380.0, 9.0);
        } else {
            d.configurar_grupo_pilotes_o_micropilotes(app.obra(), cur, foundation::FormaPilote::CircularInSitu, 0.45, 1.35, 650.0, 0.0);
        }
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "UNIENC_BTN_DIM_ENC") {
        auto& d = app.dlg_opciones_uniones_y_encepados_pilotes();
        d.dimensionar_encepado_en_vivo(app.obra());
        d.dimensionar_viga_asociada_en_vivo(app.obra());
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "UNIENC_TOG_VIGA") {
        auto& d = app.dlg_opciones_uniones_y_encepados_pilotes();
        const auto& sec = d.viga_asociada().seccion_armado;
        const bool next_cen = (d.viga_asociada().tipo != model::TipoElementoCimentacion::VigaCentradora);
        d.configurar_viga_centradora_o_atado(
            app.obra(), next_cen, sec.ancho_b_m, sec.canto_h_m,
            sec.num_barras_sup, sec.diametro_sup_mm, sec.num_barras_inf, sec.diametro_inf_mm,
            sec.diametro_estribos_mm, sec.separacion_estribos_m);
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "UNIENC_ADD_ENC") {
        app.dlg_opciones_uniones_y_encepados_pilotes().crear_nuevo_encepado_en_arranque(
            app.obra(), app.last_solver_summary(), app.last_foundation_model_mut(), 0, 4, false);
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "CAD_APPLY_QUICK_XYZ") {
        app.apply_exact_coordinate_expression(app.drawing_state().coord_quick_expression);
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "CAD_OPEN_MODAL_XYZ") {
        app.set_active_modal_dialog(ActiveModalDialog::CoordenadasExactas);
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "CAD_COORD_MODE_ABS") {
        app.drawing_state().coord_input_relative = false;
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "CAD_COORD_MODE_REL") {
        app.drawing_state().coord_input_relative = true;
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "CAD_MODAL_XYZ_OK") {
        app.confirm_exact_coordinates_dialog();
        RefreshAllWindows(ctx);
        return;
    }

    // 3. Acciones de los diálogos Nueva Obra, Asistente, Datos Generales y Estados Límite
    if (action == "BTN_NO_BROWSE" || action == "WELCOME_OPEN") {
        wchar_t file_buf[MAX_PATH] = L"";
        OPENFILENAMEW ofn{};
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = ctx->hwnd_main;
        ofn.lpstrFilter = L"Obras de CYPE 3D (*.ed3)\0*.ed3\0Todos los ficheros (*.*)\0*.*\0";
        ofn.lpstrFile = file_buf;
        ofn.nMaxFile = MAX_PATH;
        ofn.lpstrDefExt = L"ed3";
        if (action == "BTN_NO_BROWSE") {
            ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
            if (GetSaveFileNameW(&ofn)) {
                std::filesystem::path p(file_buf);
                app.dlg_nueva_obra().set_directorio(p.parent_path().string());
                app.dlg_nueva_obra().set_nombre_fichero(p.stem().string());
            }
        } else {
            ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
            if (GetOpenFileNameW(&ofn)) {
                std::filesystem::path p(file_buf);
                if (app.obra_mut().load_ed3(p)) {
                    app.obra_mut().set_abierta(true);
                    app.welcome_screen().add_recent_file(p.string(), app.obra().datos_generales().descripcion);
                }
            }
        }
        RefreshAllWindows(ctx);
        return;
    }

    if (action.rfind("WELCOME_MRU_", 0) == 0) {
        const std::size_t idx = static_cast<std::size_t>(std::stoul(action.substr(12)));
        const auto& recents = app.welcome_screen().ultimos_ficheros();
        if (idx < recents.size()) {
            const std::filesystem::path p(recents[idx].display_path);
            if (std::filesystem::exists(p) && app.obra_mut().load_ed3(p)) {
                app.obra_mut().set_abierta(true);
            } else {
                app.load_default_demo_project();
            }
        }
        RefreshAllWindows(ctx);
        return;
    }

    if (action == "WIZ_MODE_VACIA")    { app.wizard_nueva_obra().set_modo_seleccionado(ModoCreacionNuevaObra::ObraVacia); RefreshAllWindows(ctx); return; }
    if (action == "WIZ_MODE_IFC")      { app.wizard_nueva_obra().set_modo_seleccionado(ModoCreacionNuevaObra::IntroduccionAutomaticaIFC); RefreshAllWindows(ctx); return; }
    if (action == "WIZ_MODE_DXF")      { app.wizard_nueva_obra().set_modo_seleccionado(ModoCreacionNuevaObra::ImportacionDxfDwgTxt); RefreshAllWindows(ctx); return; }
    if (action == "WIZ_MODE_PORTICOS") { app.wizard_nueva_obra().set_modo_seleccionado(ModoCreacionNuevaObra::GeneradorPorticos); RefreshAllWindows(ctx); return; }

    if (action == "DG_SUB_NORMAS")     { dlg.set_submodal_activo(SubmodalDatosGenerales::Normas); RefreshAllWindows(ctx); return; }
    if (action == "DG_SUB_MADERA")     { dlg.set_submodal_activo(SubmodalDatosGenerales::Madera); RefreshAllWindows(ctx); return; }
    if (action == "DG_SUB_ALUMINIO")   { dlg.set_submodal_activo(SubmodalDatosGenerales::Aluminio); RefreshAllWindows(ctx); return; }
    if (action == "DG_SUB_SISMO")      { dlg.set_submodal_activo(SubmodalDatosGenerales::SismoDinamico); RefreshAllWindows(ctx); return; }
    if (action == "DG_SUB_FUEGO")      { dlg.set_submodal_activo(SubmodalDatosGenerales::ResistenciaFuego); RefreshAllWindows(ctx); return; }
    if (action == "DG_SUB_HORMIGON")   { dlg.set_submodal_activo(SubmodalDatosGenerales::HormigonArmado); RefreshAllWindows(ctx); return; }
    if (action == "DG_SUB_HIPOTESIS")  { dlg.set_submodal_activo(SubmodalDatosGenerales::HipotesisAdicionales); RefreshAllWindows(ctx); return; }
    if (action == "DG_SUB_OPCIONES")   { dlg.set_submodal_activo(SubmodalDatosGenerales::OpcionesCalculo); RefreshAllWindows(ctx); return; }
    if (action == "DG_SUB_CLOSE")      { dlg.set_submodal_activo(SubmodalDatosGenerales::Ninguno); RefreshAllWindows(ctx); return; }

    if (action == "DG_PRESET_ESP")     { dlg.aplicar_asistente_normativo("ESPANA_CE_CTE"); RefreshAllWindows(ctx); return; }
    if (action == "DG_PRESET_EURO")    { dlg.aplicar_asistente_normativo("EUROCODIGOS"); RefreshAllWindows(ctx); return; }
    if (action == "DG_PRESET_USA")     { dlg.aplicar_asistente_normativo("INTERNACIONAL_USA"); RefreshAllWindows(ctx); return; }

    if (action == "DG_TOGGLE_SISMO") {
        dlg.set_sismo_dinamico_activo(!dg.con_sismo_dinamico);
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "DG_TOGGLE_FUEGO") {
        dlg.set_resistencia_fuego_activa(!dg.resistencia_al_fuego_activa);
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "DG_TOGGLE_FUEGO_PROT") {
        auto& cf = dlg.config_fuego_mut();
        cf.tipo_proteccion_acero = (cf.tipo_proteccion_acero == codes::TipoRevestimientoIgnifugo::SinProteccion)
            ? codes::TipoRevestimientoIgnifugo::PinturaIntumescente
            : codes::TipoRevestimientoIgnifugo::SinProteccion;
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "DG_TOGGLE_DESLIZ_ZAP") {
        dg.verificar_deslizamiento_zapatas = !dg.verificar_deslizamiento_zapatas;
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "DG_TOGGLE_PIL_ROZ_NEG") {
        dg.pilotes_hormigon.considerar_esfuerzos_axil_reducido = !dg.pilotes_hormigon.considerar_esfuerzos_axil_reducido;
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "DG_TOGGLE_PIL_PANDEO") {
        dg.pilotes_hormigon.analisis_estabilidad_lateral = !dg.pilotes_hormigon.analisis_estabilidad_lateral;
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "DG_TAB_PILOTES")      { dlg.set_pestana_terreno_activa(PestanaPilotesTerreno::PilotesHormigonArmado); RefreshAllWindows(ctx); return; }
    if (action == "DG_TAB_MICROPILOTES") { dlg.set_pestana_terreno_activa(PestanaPilotesTerreno::Micropilotes); RefreshAllWindows(ctx); return; }
    if (action == "DG_CYCLE_SOIL_PRESET") {
        static std::size_t soil_idx = 0;
        const double pers_presets[] = {0.15, 0.20, 0.25, 0.30, 0.40};
        const double acc_presets[]  = {0.22, 0.30, 0.38, 0.45, 0.60};
        soil_idx = (soil_idx + 1) % 5;
        dg.tension_terreno_persistente_mpa = pers_presets[soil_idx];
        dg.tension_terreno_accidental_mpa  = acc_presets[soil_idx];
        RefreshAllWindows(ctx);
        return;
    }

    if (action == "DG_ADD_HIP_Q") { app.obra_mut().add_hipotesis_carga("Q_Uso", "Sobrecarga de uso adicional", 2); RefreshAllWindows(ctx); return; }
    if (action == "DG_ADD_HIP_W") { app.obra_mut().add_hipotesis_carga("V_Viento", "Viento adicional", 3); RefreshAllWindows(ctx); return; }
    if (action == "DG_ADD_HIP_N") { app.obra_mut().add_hipotesis_carga("N_Nieve", "Sobrecarga de nieve", 5); RefreshAllWindows(ctx); return; }
    if (action == "DG_ADD_HIP_T") { app.obra_mut().add_hipotesis_carga("T_Temp", "Acción térmica", 6); RefreshAllWindows(ctx); return; }

    if (action == "DG_UNIT_SI")  { dg.sistema_unidades = units::UnitSystem::SI; RefreshAllWindows(ctx); return; }
    if (action == "DG_UNIT_MKS") { dg.sistema_unidades = units::UnitSystem::MKS; RefreshAllWindows(ctx); return; }
    if (action == "DG_UNIT_IMP") { dg.sistema_unidades = units::UnitSystem::Imperial; RefreshAllWindows(ctx); return; }

    if (action == "DG_OPEN_ESTADOS_LIMITE") {
        dlg.dialogo_estados_limite().load_from_obra(app.obra());
        dlg.dialogo_estados_limite().config_mut() = dg.estados_limite;
        app.set_active_modal_dialog(ActiveModalDialog::EstadosLimite);
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "EL_CRIT_CTE")    { dg.estados_limite.criterio_acero_laminado = "CTE"; dlg.dialogo_estados_limite().config_mut().criterio_acero_laminado = "CTE"; RefreshAllWindows(ctx); return; }
    if (action == "EL_CRIT_EC")     { dg.estados_limite.criterio_acero_laminado = "EC";  dlg.dialogo_estados_limite().config_mut().criterio_acero_laminado = "EC";  RefreshAllWindows(ctx); return; }
    if (action == "EL_TOGGLE_DESPL"){ dg.estados_limite.comprobar_desplazamientos = !dg.estados_limite.comprobar_desplazamientos; dlg.dialogo_estados_limite().config_mut().comprobar_desplazamientos = dg.estados_limite.comprobar_desplazamientos; RefreshAllWindows(ctx); return; }
    if (action == "EL_TOGGLE_TERR") { dg.estados_limite.comprobar_tensiones_terreno = !dg.estados_limite.comprobar_tensiones_terreno; dlg.dialogo_estados_limite().config_mut().comprobar_tensiones_terreno = dg.estados_limite.comprobar_tensiones_terreno; RefreshAllWindows(ctx); return; }
    if (action == "EL_OK") {
        if (dlg.modo_asistente_inicial()) {
            app.confirm_dialogo_datos_generales();
            if (!app.obra().estructura().barras.empty()) {
                app.execute_command("Calculo_calcular");
                app.execute_command("Calculo_comprueba_elementos");
                if (auto* av = app.mdi_manager().active_view_mut()) {
                    av->camera.zoom_extents(app.obra().bounding_box(), av->rect.width, av->rect.height);
                }
            }
        } else {
            app.set_active_modal_dialog(ActiveModalDialog::DatosGenerales);
        }
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "EL_BACK" || action == "MODAL_BACK") {
        app.step_back_modal_dialog();
        RefreshAllWindows(ctx);
        return;
    }

    // Fase 23 (A-065): Controles interactivos de DialogoGeneradorViento3dYOrografia
    if (action == "W3D_TAB_0") { app.dlg_generador_viento_3d().set_active_tab_index(0); RefreshAllWindows(ctx); return; }
    if (action == "W3D_TAB_1") { app.dlg_generador_viento_3d().set_active_tab_index(1); RefreshAllWindows(ctx); return; }
    if (action == "W3D_TAB_2") { app.dlg_generador_viento_3d().set_active_tab_index(2); RefreshAllWindows(ctx); return; }
    if (action == "W3D_CYC_NORMA") { app.dlg_generador_viento_3d().ciclar_norma(app.obra()); RefreshAllWindows(ctx); return; }
    if (action == "W3D_CYC_ASP")   { app.dlg_generador_viento_3d().ciclar_aspereza(app.obra()); RefreshAllWindows(ctx); return; }
    if (action == "W3D_CYC_CERR")  { app.dlg_generador_viento_3d().ciclar_modo_cerramiento(app.obra()); RefreshAllWindows(ctx); return; }
    if (action == "W3D_CYC_CUB")   { app.dlg_generador_viento_3d().ciclar_tipologia_cubierta(app.obra()); RefreshAllWindows(ctx); return; }
    if (action == "W3D_CYC_OROG")  { app.dlg_generador_viento_3d().ciclar_tipo_orografia_rumbo_activo(app.obra()); RefreshAllWindows(ctx); return; }
    if (action == "W3D_COPY_OROG_ALL") { app.dlg_generador_viento_3d().copiar_orografia_a_todos_los_rumbos(app.obra()); RefreshAllWindows(ctx); return; }
    if (action == "W3D_TOG_CSCD") {
        app.dlg_generador_viento_3d().config_mut().calcular_cscd_dinamico = !app.dlg_generador_viento_3d().config().calcular_cscd_dinamico;
        app.dlg_generador_viento_3d().actualizar_previsualizacion(app.obra());
        RefreshAllWindows(ctx);
        return;
    }
    if (action.rfind("W3D_SEL_RUMBO_", 0) == 0) {
        const int r = std::stoi(action.substr(14));
        if (r >= 0 && r < 4) {
            app.dlg_generador_viento_3d().set_rumbo_seleccionado(static_cast<codes::RumboVientoCardinal>(r));
            app.dlg_generador_viento_3d().actualizar_previsualizacion(app.obra());
        }
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "W3D_TOG_RUMBO_ACT") {
        const std::size_t r = static_cast<std::size_t>(app.dlg_generador_viento_3d().rumbo_seleccionado());
        app.dlg_generador_viento_3d().config_mut().rumbos_activos[r] = !app.dlg_generador_viento_3d().config().rumbos_activos[r];
        app.dlg_generador_viento_3d().actualizar_previsualizacion(app.obra());
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "W3D_TOG_PANYOS") {
        app.dlg_generador_viento_3d().config_mut().aplicar_sobre_panyos = !app.dlg_generador_viento_3d().config().aplicar_sobre_panyos;
        app.dlg_generador_viento_3d().actualizar_previsualizacion(app.obra());
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "W3D_TOG_LAMINAS") {
        app.dlg_generador_viento_3d().config_mut().aplicar_sobre_laminas = !app.dlg_generador_viento_3d().config().aplicar_sobre_laminas;
        app.dlg_generador_viento_3d().actualizar_previsualizacion(app.obra());
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "W3D_TOG_ZONAS") {
        app.dlg_generador_viento_3d().config_mut().zonificar_bordes_esquinas = !app.dlg_generador_viento_3d().config().zonificar_bordes_esquinas;
        app.dlg_generador_viento_3d().actualizar_previsualizacion(app.obra());
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "W3D_TOG_PLANTAS") {
        app.dlg_generador_viento_3d().config_mut().generar_cargas_en_plantas = !app.dlg_generador_viento_3d().config().generar_cargas_en_plantas;
        app.dlg_generador_viento_3d().actualizar_previsualizacion(app.obra());
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "EDIT_W3D_VB")      { BeginEditField(ctx, GuiEditField::Viento3dVelocidadVb, FormatDoubleCompact(app.dlg_generador_viento_3d().config().velocidad_basica_vb_m_s, 1)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_W3D_HP")      { BeginEditField(ctx, GuiEditField::Viento3dAlturaPetoHp, FormatDoubleCompact(app.dlg_generador_viento_3d().config().altura_peto_cubierta_hp_m, 2)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_W3D_OROG_H")  { BeginEditField(ctx, GuiEditField::Viento3dOrogAlturaCrestaH, FormatDoubleCompact(app.dlg_generador_viento_3d().perfil_orografico_activo().altura_cresta_h_m, 1)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_W3D_OROG_LU") { BeginEditField(ctx, GuiEditField::Viento3dOrogLongBarloventoLu, FormatDoubleCompact(app.dlg_generador_viento_3d().perfil_orografico_activo().longitud_barlovento_lu_m, 1)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_W3D_OROG_LD") { BeginEditField(ctx, GuiEditField::Viento3dOrogLongSotaventoLd, FormatDoubleCompact(app.dlg_generador_viento_3d().perfil_orografico_activo().longitud_sotavento_ld_m, 1)); RefreshAllWindows(ctx); return; }
    if (action == "EDIT_W3D_OROG_X")  { BeginEditField(ctx, GuiEditField::Viento3dOrogDistanciaX, FormatDoubleCompact(app.dlg_generador_viento_3d().perfil_orografico_activo().distancia_edificio_x_m, 1)); RefreshAllWindows(ctx); return; }
    if (action == "W3D_BTN_REPORT") {
        ctx->show_report_modal = true;
        ctx->report_modal_title = "Memoria Justificativa — Viento 3D y Efectos Orográficos (veviento.dll / vientoorog.dll)";
        ctx->report_modal_body = app.dlg_generador_viento_3d().generar_listado_justificativo(app.obra());
        RefreshAllWindows(ctx);
        return;
    }

    if (action == "MODAL_CANCEL") {
        ctx->show_report_modal = false;
        app.cancel_modal_dialog();
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "MODAL_OK") {
        if (ctx->show_report_modal) {
            ctx->show_report_modal = false;
        } else if (app.active_modal_dialog() == ActiveModalDialog::CoordenadasExactas) {
            app.confirm_exact_coordinates_dialog();
        } else if (app.confirm_active_node_or_bar_modal_dialog()) {
            // Confirmado diálogo modal de Nudos o Propiedades de Barras (A-036)
        } else if (app.active_modal_dialog() == ActiveModalDialog::NuevaObraClave) {
            app.confirm_dialogo_nueva_obra();
        } else if (app.active_modal_dialog() == ActiveModalDialog::AsistenteNuevaObra) {
            app.confirm_asistente_nueva_obra();
        } else if (app.active_modal_dialog() == ActiveModalDialog::GeneradorPorticos) {
            app.confirm_generador_porticos_dialog();
        } else if (app.active_modal_dialog() == ActiveModalDialog::ImportacionDxfIfc) {
            app.confirm_importacion_dxf_ifc_dialog();
        } else if (app.active_modal_dialog() == ActiveModalDialog::ConsultaResultados3d) {
            app.confirm_consulta_resultados_3d_dialog();
        } else if (app.active_modal_dialog() == ActiveModalDialog::EdicionElementoCimentacion) {
            app.confirm_edicion_cimentacion_dialog();
        } else if (app.active_modal_dialog() == ActiveModalDialog::EdicionPlacaAnclaje) {
            app.confirm_edicion_placa_anclaje_dialog();
        } else if (app.active_modal_dialog() == ActiveModalDialog::ExportacionFichero) {
            app.confirm_exportacion_fichero_dialog();
        } else if (app.active_modal_dialog() == ActiveModalDialog::EditorPilarHormigon) {
            app.confirm_editor_pilar_hormigon_dialog();
        } else if (app.active_modal_dialog() == ActiveModalDialog::EditorVigaPorticoHormigon) {
            app.confirm_editor_viga_hormigon_dialog();
        } else if (app.active_modal_dialog() == ActiveModalDialog::EditorUnionMetalica) {
            app.confirm_editor_union_metalica_dialog();
        } else if (app.active_modal_dialog() == ActiveModalDialog::GestionArchivosEd3) {
            app.confirm_gestion_archivos_ed3_save();
        } else if (app.active_modal_dialog() == ActiveModalDialog::RejillaTrabajo) {
            app.confirm_rejilla_trabajo_dialog();
        } else if (app.active_modal_dialog() == ActiveModalDialog::PushoverCapacidad) {
            app.confirm_pushover_capacidad_dialog();
        } else if (app.active_modal_dialog() == ActiveModalDialog::ResistenciaFuego) {
            app.confirm_resistencia_fuego_dialog();
        } else if (app.active_modal_dialog() == ActiveModalDialog::OpcionesCimentacion) {
            app.confirm_opciones_cimentacion_dialog();
        } else if (app.active_modal_dialog() == ActiveModalDialog::PropiedadesLaminaMef) {
            app.confirm_propiedades_lamina_mef_dialog();
        } else if (app.active_modal_dialog() == ActiveModalDialog::BibliotecaPerfiles) {
            app.confirm_biblioteca_perfiles_dialog();
        } else if (app.active_modal_dialog() == ActiveModalDialog::GestionCapasReferencias) {
            app.confirm_gestion_capas_referencias_dialog();
        } else if (app.active_modal_dialog() == ActiveModalDialog::NivelesPlantas) {
            app.confirm_niveles_plantas_dialog();
        } else if (app.active_modal_dialog() == ActiveModalDialog::CuadrosTirantesRotulas) {
            app.confirm_cuadros_tirantes_rotulas_dialog();
        } else if (app.active_modal_dialog() == ActiveModalDialog::CompositorPlanosObra) {
            app.confirm_compositor_planos_obra_dialog();
        } else if (app.active_modal_dialog() == ActiveModalDialog::GestionVistasMdi) {
            app.confirm_gestion_vistas_mdi_dialog();
        } else if (app.active_modal_dialog() == ActiveModalDialog::PiezasAgrupacionesFlecha) {
            app.confirm_piezas_agrupaciones_flecha_dialog();
        } else if (app.active_modal_dialog() == ActiveModalDialog::ConfiguradorListadosObra) {
            app.confirm_configurador_listados_obra_dialog(app.dlg_configurador_listados_obra().formato_activo());
        } else if (app.active_modal_dialog() == ActiveModalDialog::DiafragmasYLigaduras) {
            app.confirm_diafragmas_y_ligaduras_dialog();
        } else if (app.active_modal_dialog() == ActiveModalDialog::ComprobacionBarraDetallada) {
            app.confirm_comprobacion_barra_detallada_dialog();
        } else if (app.active_modal_dialog() == ActiveModalDialog::BimServerCenter) {
            app.confirm_bim_server_center_dialog(true);
        } else if (app.active_modal_dialog() == ActiveModalDialog::HipotesisYCombinaciones) {
            app.confirm_hipotesis_y_combinaciones_dialog();
        } else if (app.active_modal_dialog() == ActiveModalDialog::PlantillasDxfYEscalasCargas) {
            app.confirm_plantillas_dxf_y_escalas_cargas_dialog();
        } else if (app.active_modal_dialog() == ActiveModalDialog::AnalisisModalYPandeoGlobal) {
            app.confirm_analisis_modal_y_pandeo_global_dialog();
            ctx->show_deformed_3d = true;
        } else if (app.active_modal_dialog() == ActiveModalDialog::AnalisisNoLinealYPandeoBarras) {
            app.confirm_analisis_no_lineal_y_pandeo_barras_dialog();
        } else if (app.active_modal_dialog() == ActiveModalDialog::VisorIncidenciasYEmpresillado) {
            app.confirm_visor_incidencias_y_empresillado_dialog();
        } else if (app.active_modal_dialog() == ActiveModalDialog::OpcionesUnionesYEncepadosPilotes) {
            app.confirm_opciones_uniones_y_encepados_pilotes_dialog();
        } else if (app.active_modal_dialog() == ActiveModalDialog::GeneradorViento3dYOrografia) {
            app.confirm_generador_viento_3d_y_orografia_dialog();
            ctx->show_loads_3d = true;
        } else if (app.active_modal_dialog() == ActiveModalDialog::DatosGenerales ||
                   app.active_modal_dialog() == ActiveModalDialog::EstadosLimite) {
            app.confirm_dialogo_datos_generales();
            if (!app.obra().estructura().barras.empty()) {
                app.execute_command("Calculo_calcular");
                app.execute_command("Calculo_comprueba_elementos");
                if (auto* av = app.mdi_manager().active_view_mut()) {
                    av->camera.zoom_extents(app.obra().bounding_box(), av->rect.width, av->rect.height);
                }
            }
        }
        RefreshAllWindows(ctx);
        return;
    }

    if (action == "QAT_Welcome") {
        ctx->show_report_modal = false;
        app.close_active_obra();
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "QAT_DemoNave") {
        ctx->show_report_modal = false;
        app.load_default_demo_project();
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "QAT_ToggleTheme") {
        app.set_dark_mode(!app.is_dark_mode());
        RefreshAllWindows(ctx);
        return;
    }
    if (action.rfind("TAB_EST_", 0) == 0) {
        const std::size_t idx = static_cast<std::size_t>(std::stoul(action.substr(8)));
        app.ribbon().set_active_estructura_tab_index(idx);
        RefreshAllWindows(ctx);
        return;
    }
    if (action.rfind("CAT_VIS_", 0) == 0) {
        const std::size_t idx = static_cast<std::size_t>(std::stoul(action.substr(8)));
        const auto& cats = app.docking().panel_capas().categorias;
        if (idx < cats.size()) {
            app.docking().set_categoria_visible(cats[idx].categoria, !cats[idx].visible);
        }
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "PREF_EJES") {
        auto& p = app.docking().panel_preferencias();
        p.mostrar_ejes_locales = !p.mostrar_ejes_locales;
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "PREF_LAM") {
        auto& p = app.docking().panel_preferencias();
        p.dibujar_laminas_con_relleno = !p.dibujar_laminas_con_relleno;
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "PREF_CARGAS") {
        auto& p = app.docking().panel_preferencias();
        p.dibujar_cargas_con_relleno = !p.dibujar_cargas_con_relleno;
        RefreshAllWindows(ctx);
        return;
    }

    // Barra de capturas Snap
    auto& cap = app.docking().cad_captures_mut(app.active_solapa());
    if (action == "SNAP_EXT") { cap.extremo = !cap.extremo; app.sync_cad_configs_from_docking(); RefreshAllWindows(ctx); return; }
    if (action == "SNAP_MED") { cap.punto_medio = !cap.punto_medio; app.sync_cad_configs_from_docking(); RefreshAllWindows(ctx); return; }
    if (action == "SNAP_PER") { cap.perpendicular = !cap.perpendicular; app.sync_cad_configs_from_docking(); RefreshAllWindows(ctx); return; }
    if (action == "SNAP_INT") { cap.interseccion = !cap.interseccion; app.sync_cad_configs_from_docking(); RefreshAllWindows(ctx); return; }
    if (action == "SNAP_REJ") { cap.rejilla = !cap.rejilla; app.sync_cad_configs_from_docking(); RefreshAllWindows(ctx); return; }

    // Modos de vista 3D y resultados
    if (action == "VIEW_WIRE")   { ctx->render_mode = cad::RenderRepresentationMode::AlambricoUnifilar; RefreshAllWindows(ctx); return; }
    if (action == "VIEW_HLR")    { ctx->render_mode = cad::RenderRepresentationMode::LineaOcultaHlr; RefreshAllWindows(ctx); return; }
    if (action == "VIEW_SOLID")  { ctx->render_mode = cad::RenderRepresentationMode::PerfilRealExtruido3d; RefreshAllWindows(ctx); return; }
    if (action == "VIEW_DEF")    {
        if (app.last_deformed_scene().barras_deformadas.empty()) app.execute_command("Calculo_Desplazamientos");
        ctx->show_deformed_3d = !ctx->show_deformed_3d;
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "VIEW_FORCES") {
        if (app.last_bar_diagrams().empty()) app.execute_command("Calculo_esfuerzos");
        ctx->show_force_diagrams_3d = !ctx->show_force_diagrams_3d;
        RefreshAllWindows(ctx);
        return;
    }
    if (action == "VIEW_UTIL")   { ctx->show_utilization_colors = !ctx->show_utilization_colors; RefreshAllWindows(ctx); return; }
    if (action == "VIEW_LOADS")  { ctx->show_loads_3d = !ctx->show_loads_3d; RefreshAllWindows(ctx); return; }
    if (action == "VIEW_CONN")   { ctx->show_connections_3d = !ctx->show_connections_3d; RefreshAllWindows(ctx); return; }

    // Botones verticales de cámara 3D
    if (auto* av = app.mdi_manager().active_view_mut()) {
        if (action == "CAM_ISO")  { av->camera.set_preset_view("Isometric"); av->camera.zoom_extents(app.obra().bounding_box(), av->rect.width, av->rect.height); RefreshAllWindows(ctx); return; }
        if (action == "CAM_XY")   { av->camera.set_preset_view("XY"); av->camera.zoom_extents(app.obra().bounding_box(), av->rect.width, av->rect.height); RefreshAllWindows(ctx); return; }
        if (action == "CAM_XZ")   { av->camera.set_preset_view("XZ"); av->camera.zoom_extents(app.obra().bounding_box(), av->rect.width, av->rect.height); RefreshAllWindows(ctx); return; }
        if (action == "CAM_YZ")   { av->camera.set_preset_view("YZ"); av->camera.zoom_extents(app.obra().bounding_box(), av->rect.width, av->rect.height); RefreshAllWindows(ctx); return; }
        if (action == "CAM_EXT")  { av->camera.zoom_extents(app.obra().bounding_box(), av->rect.width, av->rect.height); RefreshAllWindows(ctx); return; }
        if (action == "CAM_ZIN")  { av->camera.zoom_wheel(1.25); RefreshAllWindows(ctx); return; }
        if (action == "CAM_ZOUT") { av->camera.zoom_wheel(0.80); RefreshAllWindows(ctx); return; }
        if (action == "CAM_PERSP") {
            av->camera.set_projection_mode(
                av->camera.projection_mode() == cad::ProjectionMode::Perspective
                    ? cad::ProjectionMode::Isometric
                    : cad::ProjectionMode::Perspective);
            RefreshAllWindows(ctx);
            return;
        }
    }

    // Comandos del Ribbon o barra superior
    const std::string cmd_id = (action.rfind("CMD:", 0) == 0) ? action.substr(4) : action;
    app.execute_command(cmd_id);

    // Si hay un nudo, barra, paño o lámina seleccionado en la vista 3D y se pulsa un comando de propiedades o cargas,
    // abrir inmediatamente el diálogo modal sobre la entidad seleccionada
    if (ctx->selected_entity.has_value()) {
        if (ctx->selected_entity->kind == cad::EntityKind::Nudo &&
            (cmd_id == "Nudo_Describir_Vinc_Ext" || cmd_id == "Nudo_Describir_Vinc_Int" ||
             cmd_id == "Carga_nudo_nueva_carga" || cmd_id == "Carga_nudo_editar_carga" ||
             cmd_id == "Carga_nudo_desp_y_giros_prescritos" || cmd_id == "Editar_hipotesis_carga_nudo")) {
            app.open_nudo_dialog_for_active_receptor(ctx->selected_entity->entity_id);
        } else if (ctx->selected_entity->kind == cad::EntityKind::Barra &&
                   (cmd_id == "Barra_Describir" || cmd_id == "Barra_DescribirMaterial" ||
                    cmd_id == "Barra_DescribirEnrase" || cmd_id == "Barra_Pandeo" ||
                    cmd_id == "Barra_Pandeo_Lateral" || cmd_id == "Barra_Flecha_Limite" ||
                    cmd_id == "Barra_Articular" || cmd_id == "Barra_Empotramiento_Extremos_Pieza" ||
                    cmd_id == "Carga_barra_nueva_carga" || cmd_id == "Carga_barra_editar_carga" ||
                    cmd_id == "Editar_hipotesis_cargas_barras")) {
            app.open_barra_dialog_for_active_receptor(ctx->selected_entity->entity_id);
        } else if (ctx->selected_entity->kind == cad::EntityKind::Panyo &&
                   (cmd_id == "nueva_superficie_carga" || cmd_id == "editar_superficie_carga" ||
                    cmd_id == "Editar_hipotesis_superficie_carga" || cmd_id == "editar_panyo")) {
            app.open_panyo_dialog_for_active_receptor(ctx->selected_entity->entity_id);
        } else if (ctx->selected_entity->kind == cad::EntityKind::Lamina &&
                   (cmd_id == "nueva_carga_lamina" || cmd_id == "editar_carga_lamina" ||
                    cmd_id == "editar_hipotesis_cargas_laminas")) {
            app.open_lamina_dialog_for_active_receptor(ctx->selected_entity->entity_id);
        }
    }

    // Si es un comando de visualización de deformada o esfuerzos, activar su capa visual 3D
    if (cmd_id == "Calculo_Desplazamientos" || cmd_id == "PO_Desplazamientos" ||
        cmd_id == "Calculo_ModosVibracion" || cmd_id == "Calculo_ModosPandeo" ||
        cmd_id == "Calculo_esfuerzos3D") {
        ctx->show_deformed_3d = true;
    } else if (cmd_id == "Calculo_esfuerzos" || cmd_id == "PO_Esfuerzos") {
        ctx->show_force_diagrams_3d = true;
    } else if (cmd_id == "exportar_bim" || cmd_id == "vincular_bim" ||
               cmd_id == "Exportacion_A_Tekla" || cmd_id == "Exportacion_A_CIS2" || cmd_id == "Exportacion_A_CSV") {
        ctx->show_report_modal = true;
        ctx->report_modal_title = "Exportación BIM / Fabricación Generada (" + cmd_id + ")";
        ctx->report_modal_body = app.last_exported_payload().substr(0, std::min<std::size_t>(1800, app.last_exported_payload().size()));
    } else if (cmd_id == "Calculo_listado_modos_vibracion") {
        ctx->show_report_modal = true;
        ctx->report_modal_title = "Listado de Modos de Vibración y Masas Participativas (sismocal.dll)";
        ctx->report_modal_body = app.last_exported_payload();
    }

    RefreshAllWindows(ctx);
}

LRESULT CALLBACK CypeAplicacionWndProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    if (msg == WM_NCCREATE) {
        const auto* cs = reinterpret_cast<const CREATESTRUCTW*>(lparam);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        return DefWindowProcW(hwnd, msg, wparam, lparam);
    }
    auto* ctx = reinterpret_cast<Win32GuiContext*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
        case WM_ERASEBKGND:
            return 1;
        case WM_SIZE: {
            if (ctx && ctx->app) {
                const int w = LOWORD(lparam);
                const int h = HIWORD(lparam);
                if (w > 0 && h > 0) {
                    ctx->app->docking().recalculate_layout(w, h, ctx->app->active_solapa());
                    if (ctx->hwnd_area_dibujo) {
                        const auto& r = ctx->app->docking().layout().cype_area_dibujo;
                        MoveWindow(ctx->hwnd_area_dibujo, r.x, r.y, r.width, r.height, TRUE);
                    }
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
            }
            return 0;
        }
        case WM_MOUSEMOVE: {
            if (ctx && ctx->app) {
                const int px = static_cast<short>(LOWORD(lparam));
                const int py = static_cast<short>(HIWORD(lparam));
                const bool full_track = !ctx->app->obra().abierta() ||
                                        ctx->app->active_modal_dialog() != ActiveModalDialog::None ||
                                        ctx->show_report_modal;
                if (full_track || py < 180) {
                    ctx->hover_mouse_x = px;
                    ctx->hover_mouse_y = py;
                    InvalidateRect(hwnd, nullptr, FALSE);
                } else if (ctx->hover_mouse_y >= 0 && ctx->hover_mouse_y < 180) {
                    ctx->hover_mouse_x = -1;
                    ctx->hover_mouse_y = -1;
                    RECT top_rc{0, 0, 4000, 180};
                    InvalidateRect(hwnd, &top_rc, FALSE);
                }
            }
            return 0;
        }
        case WM_LBUTTONDOWN: {
            if (ctx && ctx->app) {
                SetFocus(hwnd);
                const int px = static_cast<short>(LOWORD(lparam));
                const int py = static_cast<short>(HIWORD(lparam));
                const auto& lay = ctx->app->docking().layout();

                // 1. Verificar regiones interactivas registradas (en orden inverso para priorizar desplegables y submodales)
                for (auto it = ctx->hit_regions.rbegin(); it != ctx->hit_regions.rend(); ++it) {
                    if (it->rect.contains(px, py)) {
                        const std::string act = it->action_id;
                        const RectPx r = it->rect;
                        HandleHitAction(ctx, act, r);
                        return 0;
                    }
                }

                // Clic fuera de controles activos cierra desplegables, submenús del Ribbon, menú contextual 3D y confirma edición en curso
                if (ctx->open_dropdown != GuiDropdownId::None ||
                    ctx->active_edit_field != GuiEditField::None ||
                    ctx->app->context_menu_3d().visible ||
                    ctx->app->open_ribbon_submenu().visible) {
                    ctx->open_dropdown = GuiDropdownId::None;
                    ctx->app->close_viewport_context_menu();
                    ctx->app->close_ribbon_submenu();
                    CommitActiveEditField(ctx);
                    RefreshAllWindows(ctx);
                }

                // 2. Selector inferior de solapas (Estructura / Cimentación)
                if (lay.tab_solapa_estructura.contains(px, py)) {
                    ctx->app->switch_solapa(model::SolapaActiva::Estructura);
                    const auto& r = ctx->app->docking().layout().cype_area_dibujo;
                    if (ctx->hwnd_area_dibujo) MoveWindow(ctx->hwnd_area_dibujo, r.x, r.y, r.width, r.height, TRUE);
                    RefreshAllWindows(ctx);
                } else if (lay.tab_solapa_cimentacion.contains(px, py)) {
                    ctx->app->switch_solapa(model::SolapaActiva::Cimentacion);
                    const auto& r = ctx->app->docking().layout().cype_area_dibujo;
                    if (ctx->hwnd_area_dibujo) MoveWindow(ctx->hwnd_area_dibujo, r.x, r.y, r.width, r.height, TRUE);
                    RefreshAllWindows(ctx);
                }
            }
            return 0;
        }
        case WM_CHAR: {
            if (ctx && ctx->active_edit_field != GuiEditField::None) {
                const wchar_t wc = static_cast<wchar_t>(wparam);
                if (wc == L'\b') {
                    if (ctx->edit_replace_on_first_char) {
                        ctx->edit_buffer.clear();
                        ctx->edit_replace_on_first_char = false;
                    } else if (!ctx->edit_buffer.empty()) {
                        ctx->edit_buffer.pop_back();
                    }
                    InvalidateRect(hwnd, nullptr, FALSE);
                } else if (wc >= 32) {
                    if (ctx->edit_replace_on_first_char) {
                        ctx->edit_buffer.clear();
                        ctx->edit_replace_on_first_char = false;
                    }
                    const std::wstring ws(1, wc);
                    ctx->edit_buffer += core::StringUtils::wide_to_utf8(ws);
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
                return 0;
            }
            return 0;
        }
        case WM_KEYDOWN: {
            if (ctx && ctx->app) {
                if (ctx->active_edit_field != GuiEditField::None) {
                    if (wparam == VK_RETURN) {
                        const GuiEditField prev_field = ctx->active_edit_field;
                        CommitActiveEditField(ctx);
                        if (prev_field == GuiEditField::CadQuickCoordExpr && ctx->app->obra().abierta()) {
                            ctx->app->apply_exact_coordinate_expression(ctx->app->drawing_state().coord_quick_expression);
                        }
                        RefreshAllWindows(ctx);
                        return 0;
                    }
                    if (wparam == VK_ESCAPE) {
                        ctx->active_edit_field = GuiEditField::None;
                        ctx->edit_replace_on_first_char = false;
                        RefreshAllWindows(ctx);
                        return 0;
                    }
                }
                if (wparam == VK_RETURN &&
                    ctx->app->active_modal_dialog() == ActiveModalDialog::CoordenadasExactas) {
                    ctx->app->confirm_exact_coordinates_dialog();
                    RefreshAllWindows(ctx);
                    return 0;
                }
                if (wparam == VK_RETURN &&
                    ctx->active_edit_field == GuiEditField::None &&
                    ctx->app->active_modal_dialog() == ActiveModalDialog::None) {
                    if (ctx->app->handle_global_enter_key()) {
                        RefreshAllWindows(ctx);
                        return 0;
                    }
                }
                if ((GetKeyState(VK_CONTROL) & 0x8000) != 0 && ctx->active_edit_field == GuiEditField::None) {
                    if (wparam == 'Z') {
                        ctx->app->undo_last_action();
                        RefreshAllWindows(ctx);
                        return 0;
                    }
                    if (wparam == 'Y') {
                        ctx->app->redo_last_action();
                        RefreshAllWindows(ctx);
                        return 0;
                    }
                    if (wparam == 'S') {
                        ctx->app->execute_command("Archivo_Guardar");
                        RefreshAllWindows(ctx);
                        return 0;
                    }
                    if (wparam == 'N') {
                        ctx->app->execute_command("Archivo_Nuevo");
                        RefreshAllWindows(ctx);
                        return 0;
                    }
                }
                if (wparam == VK_F5) {
                    HandleHitAction(ctx, "Calculo_calcular");
                } else if (wparam == VK_ESCAPE) {
                    if (ctx->open_dropdown != GuiDropdownId::None) {
                        ctx->open_dropdown = GuiDropdownId::None;
                    } else if (ctx->app->open_ribbon_submenu().visible) {
                        ctx->app->close_ribbon_submenu();
                    } else if (ctx->app->context_menu_3d().visible) {
                        ctx->app->close_viewport_context_menu();
                    } else {
                        ctx->show_report_modal = false;
                        ctx->app->cancel_modal_dialog();
                    }
                    RefreshAllWindows(ctx);
                }
            }
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc_screen = BeginPaint(hwnd, &ps);
            RECT rc{};
            GetClientRect(hwnd, &rc);
            const int win_w = std::max(1, static_cast<int>(rc.right - rc.left));
            const int win_h = std::max(1, static_cast<int>(rc.bottom - rc.top));

            // Doble buffer GDI libre de parpadeos
            HDC mem_dc = CreateCompatibleDC(hdc_screen);
            HBITMAP mem_bmp = CreateCompatibleBitmap(hdc_screen, win_w, win_h);
            HGDIOBJ old_bmp = SelectObject(mem_dc, mem_bmp);

            PaintMainApplicationWindow(ctx, mem_dc, win_w, win_h);

            BitBlt(hdc_screen, 0, 0, win_w, win_h, mem_dc, 0, 0, SRCCOPY);
            SelectObject(mem_dc, old_bmp);
            DeleteObject(mem_bmp);
            DeleteDC(mem_dc);

            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(hwnd, msg, wparam, lparam);
    }
}

void RegisterCypeWindowClasses(HINSTANCE hinst) {
    const wchar_t* classes[] = {
        L"CypeAplicacion",
        L"CypeDialogo",
        L"CypeMiniSolapas",
        L"CypeMdiFrame",
        L"CypeDialogoInterior",
        L"CypeAreaDibujo"
    };
    for (const wchar_t* cls_name : classes) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(WNDCLASSEXW);
        wc.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC | CS_DBLCLKS;
        wc.lpfnWndProc = (std::wstring_view(cls_name) == L"CypeAreaDibujo")
                             ? CypeAreaDibujoWndProc
                             : CypeAplicacionWndProc;
        wc.hInstance = hinst;
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.hbrBackground = nullptr;
        wc.lpszClassName = cls_name;
        RegisterClassExW(&wc);
    }
}

} // namespace
#endif

int AppWindow::run_win32_window() {
#ifdef _WIN32
    HINSTANCE hinst = GetModuleHandleW(nullptr);
    RegisterCypeWindowClasses(hinst);

    Win32GuiContext ctx{};
    ctx.app = this;
    ctx.font_ui       = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                     OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    ctx.font_bold     = CreateFontW(-13, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                     OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    ctx.font_small    = CreateFontW(-11, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                     OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    ctx.font_mono     = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                     OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
    ctx.font_title_lg = CreateFontW(-26, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                     OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");

    const std::wstring wtitle = core::StringUtils::utf8_to_wide(window_title());
    HWND hwnd = CreateWindowExW(
        0,
        L"CypeAplicacion",
        wtitle.c_str(),
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, 1600, 940,
        nullptr, nullptr, hinst, &ctx
    );
    if (!hwnd) {
        return 1;
    }
    ctx.hwnd_main = hwnd;

    RECT client_rc{};
    GetClientRect(hwnd, &client_rc);
    docking_.recalculate_layout(
        std::max(800, static_cast<int>(client_rc.right - client_rc.left)),
        std::max(600, static_cast<int>(client_rc.bottom - client_rc.top)),
        obra_.solapa_activa());

    const auto& area_rc = docking_.layout().cype_area_dibujo;
    const DWORD gl_style = WS_CHILD | WS_CLIPSIBLINGS | (obra_.abierta() ? WS_VISIBLE : 0);
    HWND hwnd_gl = CreateWindowExW(
        0,
        L"CypeAreaDibujo",
        L"",
        gl_style,
        area_rc.x, area_rc.y, area_rc.width, area_rc.height,
        hwnd, nullptr, hinst, &ctx
    );
    ctx.hwnd_area_dibujo = hwnd_gl;

    ctx.gl_hdc = GetDC(hwnd_gl);
    PIXELFORMATDESCRIPTOR pfd{};
    pfd.nSize = sizeof(PIXELFORMATDESCRIPTOR);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    pfd.cDepthBits = 24;
    pfd.cStencilBits = 8;
    const int pf = ChoosePixelFormat(ctx.gl_hdc, &pfd);
    if (pf != 0) {
        SetPixelFormat(ctx.gl_hdc, pf, &pfd);
        ctx.gl_hrc = wglCreateContext(ctx.gl_hdc);
        wglMakeCurrent(ctx.gl_hdc, ctx.gl_hrc);
    }

    if (obra_.abierta()) {
        if (auto* av = mdi_manager_.active_view_mut()) {
            av->camera.zoom_extents(obra_.bounding_box(), area_rc.width, area_rc.height);
        }
    }

    ShowWindow(hwnd, SW_SHOWMAXIMIZED);
    RefreshAllWindows(&ctx);
    UpdateWindow(hwnd);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (ctx.gl_hrc) {
        wglMakeCurrent(nullptr, nullptr);
        wglDeleteContext(ctx.gl_hrc);
    }
    if (ctx.gl_hdc && hwnd_gl) {
        ReleaseDC(hwnd_gl, ctx.gl_hdc);
    }
    if (ctx.font_ui) DeleteObject(ctx.font_ui);
    if (ctx.font_bold) DeleteObject(ctx.font_bold);
    if (ctx.font_small) DeleteObject(ctx.font_small);
    if (ctx.font_mono) DeleteObject(ctx.font_mono);
    if (ctx.font_title_lg) DeleteObject(ctx.font_title_lg);
    return static_cast<int>(msg.wParam);
#else
    return run_headless_self_check();
#endif
}

} // namespace cypeclon::gui
