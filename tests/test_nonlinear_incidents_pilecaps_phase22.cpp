#include "gui/app_window.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

namespace {

void check_p22(bool cond, const char* expr, const char* file, int line) {
    if (!cond) {
        std::cerr << "[FAIL Phase 22] " << file << ":" << line << " -> " << expr << "\n";
        std::exit(1);
    }
}

#define TEST_P22_ASSERT(expr) check_p22((expr), #expr, __FILE__, __LINE__)

} // namespace

void run_nonlinear_incidents_pilecaps_phase22_tests() {
    using namespace cypeclon;

    gui::AppWindow app;
    app.load_default_demo_project();
    TEST_P22_ASSERT(app.obra().abierta());
    TEST_P22_ASSERT(!app.obra().estructura().barras.empty());

    // =========================================================================
    // 1. A-061 (P-23.1 / T-046): Combinaciones No Lineales (P-Delta, Tirantes,
    //    Levantamiento), Grupos de Pandeo y Coeficientes Beta de Wood
    // =========================================================================
    {
        // 1.1 Verificación exacta de las fórmulas de Wood extraídas con Ghidra de `elements.dll`
        const double b_intra_biart = gui::DialogoAnalisisNoLinealYPandeoBarras::calcular_vpandeo_beta_intraslacional_cype(0.0, 0.0);
        const double b_intra_biemp = gui::DialogoAnalisisNoLinealYPandeoBarras::calcular_vpandeo_beta_intraslacional_cype(1.0, 1.0);
        const double b_intra_emp_art = gui::DialogoAnalisisNoLinealYPandeoBarras::calcular_vpandeo_beta_intraslacional_cype(1.0, 0.0);
        TEST_P22_ASSERT(std::abs(b_intra_biart - 1.00) < 1e-6);
        TEST_P22_ASSERT(std::abs(b_intra_biemp - 0.50) < 1e-6);
        TEST_P22_ASSERT(std::abs(b_intra_emp_art - 0.70) < 1e-6);

        const double b_tras_biemp = gui::DialogoAnalisisNoLinealYPandeoBarras::calcular_vpandeo_beta_traslacional_cype(1.0, 1.0);
        const double b_tras_mensula = gui::DialogoAnalisisNoLinealYPandeoBarras::calcular_vpandeo_beta_traslacional_cype(1.0, 0.0);
        TEST_P22_ASSERT(std::abs(b_tras_biemp - 1.00) < 1e-6);
        TEST_P22_ASSERT(std::abs(b_tras_mensula - 2.00) < 1e-6);

        // 1.2 Pestaña 0: Combinaciones No Lineales, P-Delta y Tirantes/Levantamiento (`Calculo_CombsANL`)
        TEST_P22_ASSERT(app.execute_command("Calculo_CombsANL"));
        TEST_P22_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::AnalisisNoLinealYPandeoBarras);
        auto& dlg_anl = app.dlg_analisis_no_lineal_y_pandeo_barras();
        TEST_P22_ASSERT(dlg_anl.active_tab_index() == 0);
        TEST_P22_ASSERT(!dlg_anl.combinaciones_no_lineales().empty());

        dlg_anl.set_tolerancia_relativa_anl(1e-4);
        dlg_anl.set_max_iteraciones_anl(25);
        dlg_anl.activar_todas_las_combinaciones(true);

        const auto& filas_anl = dlg_anl.ejecutar_calculo_no_lineal_en_vivo(
            app.obra(), const_cast<solver::SolverSummary&>(app.last_solver_summary()));
        TEST_P22_ASSERT(!filas_anl.empty());
        TEST_P22_ASSERT(dlg_anl.resultados_anl().size() == filas_anl.size());
        TEST_P22_ASSERT(dlg_anl.gamma_z_maximo_obtenido() >= 1.0);
        TEST_P22_ASSERT(app.last_solver_summary().analisis_pdelta.has_value());
        TEST_P22_ASSERT(app.confirm_analisis_no_lineal_y_pandeo_barras_dialog());
        TEST_P22_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::None);

        // 1.3 Pestaña 1: Grupos de Análisis de Pandeo (`Calculo_GruAnPan` / `Calculo_CombsPanL`)
        TEST_P22_ASSERT(app.execute_command("Calculo_GruAnPan"));
        TEST_P22_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::AnalisisNoLinealYPandeoBarras);
        TEST_P22_ASSERT(dlg_anl.active_tab_index() == 1);
        const std::uint32_t b_first = app.obra().estructura().barras.front().id;
        const std::uint32_t gid = dlg_anl.crear_grupo_analisis_pandeo(
            app.obra(), "Pilares pórtico principal", {b_first}, 4);
        TEST_P22_ASSERT(gid >= 2);
        const double lcr_min = dlg_anl.ejecutar_pandeo_grupo_seleccionado(
            app.obra(), const_cast<solver::SolverSummary&>(app.last_solver_summary()));
        TEST_P22_ASSERT(lcr_min > 0.0);
        TEST_P22_ASSERT(app.last_solver_summary().analisis_pandeo_global.has_value());
        TEST_P22_ASSERT(!app.last_solver_summary().analisis_pandeo_global->modos_pandeo.empty());

        // 1.4 Pestaña 2: Asignación Automática de Coeficientes Beta (`Calculo_AsignaCoefsPan`)
        TEST_P22_ASSERT(app.execute_command("Calculo_AsignaCoefsPan"));
        TEST_P22_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::AnalisisNoLinealYPandeoBarras);
        TEST_P22_ASSERT(dlg_anl.active_tab_index() == 2);

        dlg_anl.set_estructura_traslacional_xy(app.obra(), false);
        dlg_anl.set_estructura_traslacional_xz(app.obra(), false);
        TEST_P22_ASSERT(dlg_anl.tabla_comparativa_betas().size() == app.obra().estructura().barras.size());
        const double beta_intra_pilar = dlg_anl.tabla_comparativa_betas().front().beta_xz_wood_propuesto;

        dlg_anl.set_estructura_traslacional_xy(app.obra(), true);
        dlg_anl.set_estructura_traslacional_xz(app.obra(), true);
        dlg_anl.set_aplicar_solo_a_seleccion(false);
        const double beta_tras_pilar = dlg_anl.tabla_comparativa_betas().front().beta_xz_wood_propuesto;
        TEST_P22_ASSERT(beta_tras_pilar > beta_intra_pilar);

        TEST_P22_ASSERT(app.confirm_analisis_no_lineal_y_pandeo_barras_dialog());
        const auto* b_after = app.obra().find_barra(b_first);
        TEST_P22_ASSERT(b_after != nullptr);
        TEST_P22_ASSERT(std::abs(b_after->pandeo.beta_xz - beta_tras_pilar) < 1e-4);
    }

    // =========================================================================
    // 2. A-062 (P-23.2 / T-047): Visor Global de Incidencias/Errores y
    //    Dimensionamiento de Empresillado en Perfiles Compuestos (`piezamet.dll`)
    // =========================================================================
    {
        // Forzar un perfil insuficiente en un dintel para generar una incidencia real ELU (> 100%)
        std::uint32_t dintel_id = 0;
        for (const auto& b : app.obra().estructura().barras) {
            if (b.tipo_estructural == model::TipoBarraEstructural::Viga &&
                b.perfil.find("IPE 300") != std::string::npos) {
                dintel_id = b.id;
                break;
            }
        }
        TEST_P22_ASSERT(dintel_id != 0);
        if (auto* b_mut = app.obra_mut().find_barra_mut(dintel_id)) {
            b_mut->perfil = "IPE 100";
        }
        TEST_P22_ASSERT(app.execute_command("Calculo_calcular"));
        TEST_P22_ASSERT(app.execute_command("Calculo_comprueba_elementos"));

        // Abrir visor global de incidencias (`Calculo_mostrar_errores`)
        TEST_P22_ASSERT(app.execute_command("Calculo_mostrar_errores"));
        TEST_P22_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::VisorIncidenciasYEmpresillado);
        TEST_P22_ASSERT(app.last_exported_payload().find("VISOR DE INCIDENCIAS") != std::string::npos);

        auto& dlg_inc = app.dlg_visor_incidencias_y_empresillado();
        TEST_P22_ASSERT(dlg_inc.active_tab_index() == 0);
        TEST_P22_ASSERT(dlg_inc.total_errores_no_cumple() >= 1);

        // Filtrar por Barras ELU/ELS y sólo errores
        dlg_inc.set_filtro_subsistema(gui::SubsistemaIncidenciaCalculo::BarrasEluElsFuego);
        dlg_inc.set_filtro_severidad(gui::SeveridadIncidenciaCalculo::ErrorNoCumple);
        const auto incs_bar = dlg_inc.incidencias_filtradas();
        TEST_P22_ASSERT(!incs_bar.empty());
        TEST_P22_ASSERT(incs_bar.front().severidad == gui::SeveridadIncidenciaCalculo::ErrorNoCumple);

        // Enfoque 3D directo y salto al diálogo de comprobación detallada de barra
        TEST_P22_ASSERT(app.focus_selected_incident_in_3d());
        TEST_P22_ASSERT(!app.selected_entities().empty());
        TEST_P22_ASSERT(app.jump_to_selected_incident_check_dialog());
        TEST_P22_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::ComprobacionBarraDetallada);

        // Volver a `Calculo_mostrar_errores` y ejecutar redimensionamiento óptimo automático
        TEST_P22_ASSERT(app.execute_command("Calculo_mostrar_errores"));
        const std::size_t redim_count = app.redimensionar_incidencias_con_fallo();
        TEST_P22_ASSERT(redim_count >= 1);
        TEST_P22_ASSERT(app.obra().find_barra(dintel_id)->perfil != "IPE 100");

        // Verificar también `uaut_consultar_incidencias` (filtro de Uniones y Placas)
        TEST_P22_ASSERT(app.execute_command("uaut_consultar_incidencias"));
        TEST_P22_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::VisorIncidenciasYEmpresillado);
        TEST_P22_ASSERT(dlg_inc.filtro_subsistema() == gui::SubsistemaIncidenciaCalculo::UnionesYPlacasAnclaje);

        // 2.2 Pestaña 1: Comprobación y dimensionamiento de Empresillado (`Calculo_Empresillado`)
        const std::uint32_t pilar_id = app.obra().estructura().barras.front().id;
        if (auto* p_mut = app.obra_mut().find_barra_mut(pilar_id)) {
            p_mut->perfil = "UPN 200";
            p_mut->disposicion.disposicion_compuesta = model::DisposicionCompuestaPerfil::DobleEnCajonPresillas;
            p_mut->disposicion.separacion_perfiles_mm = 100.0;
        }
        TEST_P22_ASSERT(app.execute_command("Calculo_Empresillado"));
        TEST_P22_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::VisorIncidenciasYEmpresillado);
        TEST_P22_ASSERT(dlg_inc.active_tab_index() == 1);

        dlg_inc.seleccionar_barra_empresillado(app.obra(), app.last_solver_summary(), pilar_id);
        dlg_inc.set_separacion_perfiles_mm(100.0);
        dlg_inc.set_num_tramos_presillas(3);
        dlg_inc.set_dimensiones_presilla_mm(150.0, 60.0, 4.0);
        dlg_inc.set_garganta_soldadura_presilla_mm(3.0);
        const auto& res_mal = dlg_inc.comprobar_empresillado_en_vivo(app.obra(), app.last_solver_summary());
        TEST_P22_ASSERT(!res_mal.cumple_esbeltez_cordon || !res_mal.cumple_rigidez_minima_presillas || !res_mal.cumple_global);

        const auto& res_opt = dlg_inc.dimensionar_empresillado_optimo(app.obra(), app.last_solver_summary());
        TEST_P22_ASSERT(res_opt.cumple_esbeltez_cordon);
        TEST_P22_ASSERT(res_opt.esbeltez_local_cordon_a_imin <= 50.0 + 1e-6);
        TEST_P22_ASSERT(res_opt.cumple_global);
        TEST_P22_ASSERT(res_opt.num_presillas_por_cara >= 4);
        TEST_P22_ASSERT(!res_opt.listado_justificado.empty());

        TEST_P22_ASSERT(app.confirm_visor_incidencias_y_empresillado_dialog());
        TEST_P22_ASSERT(std::abs(app.obra().find_barra(pilar_id)->disposicion.separacion_presillas_m -
                                 res_opt.paso_entre_presillas_a_m) < 1e-6);
    }

    // =========================================================================
    // 3. A-063 (P-23.3 / T-048): Opciones/Agrupación/Búsqueda de Uniones y
    //    Editor Avanzado de Encepados sobre 1..9 Pilotes/Micropilotes y Vigas
    // =========================================================================
    {
        // 3.1 Pestaña 0: Opciones de cálculo, agrupación y búsqueda de uniones (`uaut_opcs_calculo`, `ued_agrupar`, `ued_Buscar`)
        TEST_P22_ASSERT(app.execute_command("uaut_opcs_calculo"));
        TEST_P22_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::OpcionesUnionesYEncepadosPilotes);
        auto& dlg_ue = app.dlg_opciones_uniones_y_encepados_pilotes();
        TEST_P22_ASSERT(dlg_ue.active_tab_index() == 0);

        auto& op_u = dlg_ue.opciones_uniones_mut();
        op_u.preferir_uniones_atornilladas = true;
        op_u.emplear_tornillos_pretensados = true;
        op_u.clase_tornillos_pretensados = connections::ClaseAceroTornillo::Clase_10_9;
        op_u.diametro_defecto_pretensados = "M24";
        op_u.garganta_minima_soldadura_mm = 6.0;
        op_u.transferir_automaticamente_rigideces_sj_al_modelo = true;

        const std::size_t n_uniones = dlg_ue.regenerar_y_aplicar_opciones_uniones(
            app.obra_mut(), app.last_solver_summary(),
            const_cast<std::vector<connections::UnionEstructural3d>&>(app.last_connections()));
        TEST_P22_ASSERT(n_uniones >= 3);

        bool found_m24_pret = false;
        for (const auto& u : app.last_connections()) {
            for (const auto& gt : u.grupos_tornillos) {
                if (gt.diametro_designacion == "M24" && gt.pretensados &&
                    gt.clase == connections::ClaseAceroTornillo::Clase_10_9) {
                    found_m24_pret = true;
                }
            }
        }
        TEST_P22_ASSERT(found_m24_pret);

        // Agrupar y desagrupar por tipología (`ued_agrupar` / `ued_desagrupar`)
        TEST_P22_ASSERT(app.execute_command("ued_agrupar"));
        const std::size_t n_grupos_agrup = dlg_ue.resumen_grupos_uniones().size();
        TEST_P22_ASSERT(n_grupos_agrup >= 1 && n_grupos_agrup <= n_uniones);

        TEST_P22_ASSERT(app.execute_command("ued_desagrupar"));
        TEST_P22_ASSERT(dlg_ue.resumen_grupos_uniones().size() == n_uniones);

        // Buscador de uniones (`ued_Buscar`)
        TEST_P22_ASSERT(app.execute_command("ued_Buscar"));
        dlg_ue.set_texto_busqueda_uniones("Pilar-Viga");
        const auto busq_pv = dlg_ue.buscar_uniones(app.last_connections());
        TEST_P22_ASSERT(!busq_pv.empty());
        TEST_P22_ASSERT(busq_pv.size() < app.last_connections().size());

        dlg_ue.set_texto_busqueda_uniones("");
        dlg_ue.set_filtro_tipologia(true, connections::TipologiaUnionEstructural::PlacaAnclajeBasePilar);
        const auto busq_base = dlg_ue.buscar_uniones(app.last_connections());
        TEST_P22_ASSERT(!busq_base.empty());
        dlg_ue.set_filtro_tipologia(false);

        // 3.2 Pestaña 1: Editor Avanzado de Encepados (1..9 Pilotes y Micropilotes) + Vigas Centradoras/Atado (`opciones_encepados`)
        app.switch_solapa(model::SolapaActiva::Cimentacion);
        TEST_P22_ASSERT(app.execute_command("opciones_encepados"));
        TEST_P22_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::OpcionesUnionesYEncepadosPilotes);
        TEST_P22_ASSERT(dlg_ue.active_tab_index() == 1);

        // Verificar generación geométrica y comprobación por bielas y tirantes para 1..9 pilotes
        for (std::uint32_t np = 1; np <= 9; ++np) {
            dlg_ue.configurar_grupo_pilotes_o_micropilotes(
                app.obra(), np, foundation::FormaPilote::CircularInSitu, 0.45, 1.35, 650.0, 0.0);
            TEST_P22_ASSERT(dlg_ue.encepado_borrador().pilotes.size() == np);
            TEST_P22_ASSERT(dlg_ue.resultado_encepado().angulo_biela_comprimida_deg > 0.0);
        }

        // Configurar micropilotes tubulares (grupo de 5 micropilotes en quincunce) y dimensionar en vivo
        dlg_ue.configurar_grupo_pilotes_o_micropilotes(
            app.obra(), 5, foundation::FormaPilote::MicropiloteTubular, 0.22, 0.80, 420.0, 10.0);
        TEST_P22_ASSERT(dlg_ue.encepado_borrador().pilotes.size() == 5);
        TEST_P22_ASSERT(dlg_ue.encepado_borrador().pilote_catalogo.codigo.find("MP-D") != std::string::npos);

        const auto& res_enc = dlg_ue.dimensionar_encepado_en_vivo(app.obra());
        TEST_P22_ASSERT(res_enc.cumple_global);
        TEST_P22_ASSERT(res_enc.capacidad_tirante_rd_kn >= res_enc.traccion_tirante_ed_kn);

        // Configurar y dimensionar viga centradora asociada (`vigacim.dll`)
        dlg_ue.configurar_viga_centradora_o_atado(app.obra(), true, 0.40, 0.60, 4, 20.0, 4, 16.0, 8.0, 0.15);
        const auto& res_vg = dlg_ue.dimensionar_viga_asociada_en_vivo(app.obra());
        TEST_P22_ASSERT(res_vg.cumple_global);

        TEST_P22_ASSERT(app.confirm_opciones_uniones_y_encepados_pilotes_dialog());
        TEST_P22_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::None);
        TEST_P22_ASSERT(!app.last_foundation_model().encepados.empty());
        TEST_P22_ASSERT(app.last_foundation_model().encepados[dlg_ue.encepado_activo_index()].pilotes.size() >= 5);
    }
}
