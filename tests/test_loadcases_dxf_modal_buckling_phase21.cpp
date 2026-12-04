#include "gui/app_window.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

namespace {

void check_p21(bool cond, const char* expr, const char* file, int line) {
    if (!cond) {
        std::cerr << "[FAIL Phase 21] " << file << ":" << line << " -> " << expr << "\n";
        std::exit(1);
    }
}

#define TEST_P21_ASSERT(expr) check_p21((expr), #expr, __FILE__, __LINE__)

} // namespace

void run_loadcases_dxf_modal_buckling_phase21_tests() {
    using namespace cypeclon;
    using namespace cypeclon::gui;

    AppWindow app;
    app.load_default_demo_project();

    // =========================================================================
    // 1. A-058 (`P-22.1` / `T-043`): Diálogo Modal Interactivo de Gestión de
    //    Hipótesis de Carga Adicionales, Simultaneidad/Compatibilidad y Tablas
    //    de Combinaciones ELU/ELS (`ghipocal.dll`, `sestlim.dll`, `combs.dll`)
    // =========================================================================
    TEST_P21_ASSERT(app.execute_command("Acciones_HipotesisAdicionales"));
    TEST_P21_ASSERT(app.active_modal_dialog() == ActiveModalDialog::HipotesisYCombinaciones);
    TEST_P21_ASSERT(app.dlg_hipotesis_y_combinaciones().active_tab_index() == 0);

    auto& dlg_hc = app.dlg_hipotesis_y_combinaciones();
    const std::size_t hip_before = dlg_hc.hipotesis().size();
    TEST_P21_ASSERT(hip_before >= 1);

    // 1.1 Crear hipótesis adicionales por naturaleza (Sobrecarga Uso categorías A-G,
    //     Viento, Nieve, Sismo, Temperatura, Accidental y Fuego) con disposiciones
    //     Simultánea, Compatible e Incompatible
    const std::uint32_t id_q_cat_c = dlg_hc.crear_hipotesis_adicional(
        app.obra_mut(),
        "Q_CatC",
        "Sobrecarga pública concurrencia Cat. C",
        codes::NaturalezaHipotesis::SobrecargaUso,
        codes::DisposicionHipotesis::Compatible,
        codes::CodigoCategoriaUso::C_PublicaConcurrencia,
        0);
    TEST_P21_ASSERT(id_q_cat_c != 0);

    const std::uint32_t id_v1 = dlg_hc.crear_hipotesis_adicional(
        app.obra_mut(),
        "V_0deg",
        "Viento transversal +X (+cpi)",
        codes::NaturalezaHipotesis::Viento,
        codes::DisposicionHipotesis::Incompatible,
        codes::CodigoCategoriaUso::G1_CubiertaConservacion,
        1);
    const std::uint32_t id_v2 = dlg_hc.crear_hipotesis_adicional(
        app.obra_mut(),
        "V_180deg",
        "Viento transversal -X (-cpi)",
        codes::NaturalezaHipotesis::Viento,
        codes::DisposicionHipotesis::Incompatible,
        codes::CodigoCategoriaUso::G1_CubiertaConservacion,
        1);
    TEST_P21_ASSERT(id_v1 != 0 && id_v2 != 0);

    const std::uint32_t id_nieve = dlg_hc.crear_hipotesis_adicional(
        app.obra_mut(),
        "N_Cub",
        "Sobrecarga de nieve en cubierta",
        codes::NaturalezaHipotesis::Nieve,
        codes::DisposicionHipotesis::Compatible);
    const std::uint32_t id_sismo = dlg_hc.crear_hipotesis_adicional(
        app.obra_mut(),
        "SX_Din",
        "Sismo dinámico dirección X",
        codes::NaturalezaHipotesis::Sismo,
        codes::DisposicionHipotesis::Incompatible,
        codes::CodigoCategoriaUso::G1_CubiertaConservacion,
        2);
    const std::uint32_t id_temp = dlg_hc.crear_hipotesis_adicional(
        app.obra_mut(),
        "T_Verano",
        "Incremento térmico uniforme +25 °C",
        codes::NaturalezaHipotesis::Temperatura,
        codes::DisposicionHipotesis::Compatible);
    const std::uint32_t id_acc = dlg_hc.crear_hipotesis_adicional(
        app.obra_mut(),
        "A_Impacto",
        "Impacto accidental de vehículo",
        codes::NaturalezaHipotesis::Accidental,
        codes::DisposicionHipotesis::Incompatible,
        codes::CodigoCategoriaUso::G1_CubiertaConservacion,
        3);
    const std::uint32_t id_fuego = dlg_hc.crear_hipotesis_adicional(
        app.obra_mut(),
        "Af_R60",
        "Situación accidental de incendio R 60",
        codes::NaturalezaHipotesis::Fuego,
        codes::DisposicionHipotesis::Incompatible,
        codes::CodigoCategoriaUso::G1_CubiertaConservacion,
        4);
    TEST_P21_ASSERT(id_nieve != 0 && id_sismo != 0 && id_temp != 0 && id_acc != 0 && id_fuego != 0);
    TEST_P21_ASSERT(dlg_hc.hipotesis().size() == hip_before + 8);

    // Editar una hipótesis adicional (cambiar Q_CatC a Categoría E Almacenamiento y Simultánea) y eliminar T_Verano
    TEST_P21_ASSERT(dlg_hc.editar_hipotesis_por_id(
        app.obra_mut(),
        id_q_cat_c,
        "Q_CatE",
        "Sobrecarga industrial almacenamiento Cat. E",
        codes::NaturalezaHipotesis::SobrecargaUso,
        codes::DisposicionHipotesis::Simultanea,
        codes::CodigoCategoriaUso::E_Almacenamiento,
        0));
    TEST_P21_ASSERT(dlg_hc.eliminar_hipotesis_por_id(app.obra_mut(), id_temp));
    TEST_P21_ASSERT(dlg_hc.hipotesis().size() == hip_before + 7);

    // 1.2 Pestaña 2: Generador y visor de combinaciones normativas ELU y ELS
    dlg_hc.set_active_tab_index(1);
    TEST_P21_ASSERT(dlg_hc.active_tab_index() == 1);
    dlg_hc.set_coeficientes_parciales_elu(1.35, 1.00, 1.50, 0.00);
    const std::size_t total_combs = dlg_hc.regenerar_combinaciones();
    TEST_P21_ASSERT(total_combs >= 12);

    const auto combs_elu_pers = dlg_hc.consultar_combinaciones_por_situacion(
        codes::SituacionProyecto::ELU_PersistenteTransitoria);
    const auto combs_elu_sis = dlg_hc.consultar_combinaciones_por_situacion(
        codes::SituacionProyecto::ELU_Sismica);
    const auto combs_elu_acc = dlg_hc.consultar_combinaciones_por_situacion(
        codes::SituacionProyecto::ELU_Accidental);
    const auto combs_elu_fuego = dlg_hc.consultar_combinaciones_por_situacion(
        codes::SituacionProyecto::ELU_Incendio);
    const auto combs_els_car = dlg_hc.consultar_combinaciones_por_situacion(
        codes::SituacionProyecto::ELS_Caracteristica);
    const auto combs_els_frec = dlg_hc.consultar_combinaciones_por_situacion(
        codes::SituacionProyecto::ELS_Frecuente);
    const auto combs_els_qp = dlg_hc.consultar_combinaciones_por_situacion(
        codes::SituacionProyecto::ELS_Cuasipermanente);

    TEST_P21_ASSERT(!combs_elu_pers.empty());
    TEST_P21_ASSERT(!combs_elu_sis.empty());
    TEST_P21_ASSERT(!combs_elu_acc.empty());
    TEST_P21_ASSERT(!combs_elu_fuego.empty());
    TEST_P21_ASSERT(!combs_els_car.empty());
    TEST_P21_ASSERT(!combs_els_frec.empty());
    TEST_P21_ASSERT(!combs_els_qp.empty());

    // Verificar que las dos hipótesis de viento incompatibles (V_0deg y V_180deg, grupo 1)
    // nunca actúan simultáneamente en la misma combinación ELU
    for (const auto& c : combs_elu_pers) {
        const double cv1 = c.coeficiente_de(id_v1);
        const double cv2 = c.coeficiente_de(id_v2);
        TEST_P21_ASSERT(!(cv1 > 0.0 && cv2 > 0.0));
    }

    TEST_P21_ASSERT(app.confirm_hipotesis_y_combinaciones_dialog());
    TEST_P21_ASSERT(app.active_modal_dialog() == ActiveModalDialog::None);

    // =========================================================================
    // 2. A-059 (`P-22.2` / `T-044`): Diálogo Modal Interactivo de Gestión de
    //    Plantillas DXF/DWG 2D/3D de Referencia (`Planos_PlantillasDXF`, `dxflib.dll`)
    //    y Escalas/Filtro de Visualización de Cargas (`Carga_escalas`, `Carga_visible`)
    // =========================================================================
    TEST_P21_ASSERT(app.execute_command("Planos_PlantillasDXF"));
    TEST_P21_ASSERT(app.active_modal_dialog() == ActiveModalDialog::PlantillasDxfYEscalasCargas);
    TEST_P21_ASSERT(app.dlg_plantillas_dxf_y_escalas_cargas().active_tab_index() == 0);

    auto& dlg_dxf = app.dlg_plantillas_dxf_y_escalas_cargas();
    const std::size_t plt_before = dlg_dxf.plantillas().size();
    TEST_P21_ASSERT(plt_before >= 1);

    // 2.1 Importar una segunda plantilla DXF con contenido ASCII inline, cota Z = 6.0 m,
    //     desplazamiento (dX=2.0, dY=1.5), escala 1.0 y rotación 0 deg
    const std::string sample_dxf =
        "0\nSECTION\n2\nENTITIES\n"
        "0\nLINE\n8\nEJES_CUBIERTA\n10\n0.0\n20\n0.0\n30\n0.0\n11\n10.0\n21\n0.0\n31\n0.0\n"
        "0\nLINE\n8\nCORREAS_DXF\n10\n0.0\n20\n4.0\n30\n0.0\n11\n10.0\n21\n4.0\n31\n0.0\n"
        "0\nENDSEC\n0\nEOF\n";
    const std::uint32_t plt_id = dlg_dxf.importar_plantilla_dxf(
        "Plantilla Cubierta +6.00 m",
        sample_dxf,
        6.0,
        2.0,
        1.5,
        1.0,
        0.0);
    TEST_P21_ASSERT(plt_id != 0);
    TEST_P21_ASSERT(dlg_dxf.plantillas().size() == plt_before + 1);
    TEST_P21_ASSERT(dlg_dxf.plantillas().back().capas.size() == 2);
    TEST_P21_ASSERT(dlg_dxf.plantillas().back().lineas.size() == 2);

    // Desactivar visibilidad de la capa "CORREAS_DXF", activar snap y verificar reconstrucción en DxfTemplate
    TEST_P21_ASSERT(dlg_dxf.set_visibilidad_capa_dxf(plt_id, "CORREAS_DXF", false));
    dlg_dxf.set_captura_snap_plantilla_dxf(true, &app.dxf_template(), &app.snap_engine().config());
    TEST_P21_ASSERT(app.dxf_template().active());
    TEST_P21_ASSERT(app.snap_engine().config().snap_plantilla_dxf);
    const std::string composed_layer_cor = "T" + std::to_string(plt_id) + "_CORREAS_DXF";
    const std::string composed_layer_eje = "T" + std::to_string(plt_id) + "_EJES_CUBIERTA";
    TEST_P21_ASSERT(!app.dxf_template().is_layer_visible(composed_layer_cor));
    TEST_P21_ASSERT(app.dxf_template().is_layer_visible(composed_layer_eje));

    // Verificar captura snap sobre un vértice transformado de la plantilla DXF:
    // Punto local (10.0, 0.0, 0.0) + (dX=2.0, dY=1.5, Z=6.0) -> (12.0, 1.5, 6.0)
    const auto* av = app.mdi_manager().active_view();
    TEST_P21_ASSERT(av != nullptr);
    const core::Vec3d target_dxf_pt{12.0, 1.5, 6.0};
    const core::Vec3d scr_dxf = av->camera.world_to_screen(target_dxf_pt, 1200, 800);
    const auto snap_res = app.snap_engine().find_best_snap(
        app.obra(), scr_dxf.x, scr_dxf.y, av->camera, 1200, 800,
        core::Plane3d::from_point_and_normal({0.0, 0.0, 6.0}, {0.0, 0.0, 1.0}),
        std::nullopt, &app.dxf_template(), app.build_category_filter());
    TEST_P21_ASSERT(snap_res.hit);

    // 2.2 Pestaña 2: Escalas y visibilidad de cargas en vista 3D (`Carga_escalas`, `Carga_hipotesis_vista`, `Carga_visible`)
    TEST_P21_ASSERT(app.execute_command("Carga_escalas"));
    TEST_P21_ASSERT(app.active_modal_dialog() == ActiveModalDialog::PlantillasDxfYEscalasCargas);
    TEST_P21_ASSERT(dlg_dxf.active_tab_index() == 1);

    TEST_P21_ASSERT(dlg_dxf.seleccionar_hipotesis_vista_por_id(app.obra_mut(), 1));
    TEST_P21_ASSERT(dlg_dxf.hipotesis_activa_vista_id() == 1);
    const std::size_t vis_all = dlg_dxf.contar_cargas_visibles_en_hipotesis_activa(app.obra());
    TEST_P21_ASSERT(vis_all > 0);

    // Filtrar ocultando cargas puntuales en nudos y verificar reducción del conteo
    dlg_dxf.filtro_tipos_carga_mut().mostrar_cargas_puntuales_nudos = false;
    const std::size_t vis_no_punt = dlg_dxf.contar_cargas_visibles_en_hipotesis_activa(app.obra());
    TEST_P21_ASSERT(vis_no_punt < vis_all);
    dlg_dxf.filtro_tipos_carga_mut().mostrar_cargas_puntuales_nudos = true;

    // Ajustar factores de escala visual para cargas puntuales, lineales, superficiales y térmicas
    dlg_dxf.set_escalas_visuales_cargas(app.obra_mut(), 1.75, 2.25, 1.50, 1.20);
    TEST_P21_ASSERT(app.confirm_plantillas_dxf_y_escalas_cargas_dialog());
    TEST_P21_ASSERT(app.active_modal_dialog() == ActiveModalDialog::None);
    TEST_P21_ASSERT(std::abs(app.obra().estructura().config_vis_cargas.escala_cargas_puntuales - 1.75) < 1e-6);
    TEST_P21_ASSERT(std::abs(app.obra().estructura().config_vis_cargas.escala_cargas_lineales - 2.25) < 1e-6);
    TEST_P21_ASSERT(std::abs(app.obra().estructura().config_vis_cargas.escala_cargas_superficiales - 1.50) < 1e-6);
    TEST_P21_ASSERT(std::abs(app.obra().estructura().config_vis_cargas.escala_cargas_termicas - 1.20) < 1e-6);

    // =========================================================================
    // 3. A-060 (`P-22.3` / `T-045`): Diálogo Modal Interactivo de Análisis de
    //    Estabilidad Global (Modos de Pandeo Lineal lambda_cr) y Análisis
    //    Sísmico Dinámico Modal Espectral (`Calculo_CalcModal`, `Calculo_CalcPan`,
    //    `Calculo_sismo_dinamico`, `sismocal.dll`, `cyopensees.dll`)
    // =========================================================================
    TEST_P21_ASSERT(app.execute_command("Calculo_CalcModal"));
    TEST_P21_ASSERT(app.active_modal_dialog() == ActiveModalDialog::AnalisisModalYPandeoGlobal);
    TEST_P21_ASSERT(app.dlg_analisis_modal_y_pandeo_global().active_tab_index() == 0);

    auto& dlg_mp = app.dlg_analisis_modal_y_pandeo_global();
    // 3.1 Pestaña 1: Sismo dinámico modal espectral (`ResultadoAnalisisModal`)
    TEST_P21_ASSERT(!dlg_mp.curva_espectro_sd().empty());
    TEST_P21_ASSERT(dlg_mp.resultado_modal().converged);
    TEST_P21_ASSERT(!dlg_mp.resultado_modal().modos.empty());
    TEST_P21_ASSERT(dlg_mp.masa_acumulada_x_por_modo().size() == dlg_mp.resultado_modal().modos.size());
    TEST_P21_ASSERT(dlg_mp.masa_acumulada_y_por_modo().size() == dlg_mp.resultado_modal().modos.size());
    TEST_P21_ASSERT(dlg_mp.resultado_modal().cortante_basal_dinamico_x_kn > 0.0);
    TEST_P21_ASSERT(dlg_mp.resultado_modal().cortante_basal_dinamico_y_kn > 0.0);
    TEST_P21_ASSERT(dlg_mp.resultado_modal().factor_escala_cortante_basal_x >= 1.0);

    // Conmutar combinación modal de CQC a SRSS y recalcular
    dlg_mp.set_metodo_combinacion_modal(solver::MetodoCombinacionModal::SRSS);
    const auto& res_srss = dlg_mp.ejecutar_analisis_modal_espectral(
        app.obra(), const_cast<solver::SolverSummary&>(app.last_solver_summary()));
    TEST_P21_ASSERT(res_srss.converged);
    TEST_P21_ASSERT(res_srss.metodo_combinacion == solver::MetodoCombinacionModal::SRSS);

    // Activar directamente en el visor 3D la deformada del Modo de Vibración #2
    cad::EscenaDeformada3d def_vib{};
    dlg_mp.activar_deformada_modo_vibracion_en_visor_3d(
        app.obra(), app.last_solver_summary(), def_vib, 2);
    TEST_P21_ASSERT(def_vib.origen == cad::ModoOrigenDeformada::ModoVibracionSismico);
    TEST_P21_ASSERT(def_vib.caso_o_modo_id == 2);
    TEST_P21_ASSERT(!def_vib.barras_deformadas.empty());

    // 3.2 Pestaña 2: Estabilidad global y pandeo lineal (`ResultadoPandeoGlobal`, `Calculo_CalcPan`)
    TEST_P21_ASSERT(app.execute_command("Calculo_CalcPan"));
    TEST_P21_ASSERT(app.active_modal_dialog() == ActiveModalDialog::AnalisisModalYPandeoGlobal);
    TEST_P21_ASSERT(dlg_mp.active_tab_index() == 1);
    TEST_P21_ASSERT(dlg_mp.resultado_pandeo().converged);
    TEST_P21_ASSERT(!dlg_mp.resultado_pandeo().modos_pandeo.empty());
    TEST_P21_ASSERT(dlg_mp.resultado_pandeo().lambda_cr_minimo > 0.0);

    // Verificar clasificador normativo Eurocódigo 3 / CTE DB SE-A según lambda_cr < 10 y lambda_cr >= 10
    const auto clasif_sway = DialogoAnalisisModalYPandeoGlobal::clasificar_segun_lambda_cr(6.5);
    TEST_P21_ASSERT(clasif_sway.requiere_analisis_segundo_orden);
    TEST_P21_ASSERT(!clasif_sway.inestabilidad_critica);
    TEST_P21_ASSERT(clasif_sway.factor_amplificacion_sway_k_amp > 1.15);

    const auto clasif_nonsway = DialogoAnalisisModalYPandeoGlobal::clasificar_segun_lambda_cr(14.2);
    TEST_P21_ASSERT(!clasif_nonsway.requiere_analisis_segundo_orden);
    TEST_P21_ASSERT(std::abs(clasif_nonsway.factor_amplificacion_sway_k_amp - 1.0) < 1e-6);

    // Activar en el visor 3D la deformada del Modo de Pandeo #1 al confirmar el diálogo
    dlg_mp.set_selected_modo_pandeo_index(0);
    TEST_P21_ASSERT(app.confirm_analisis_modal_y_pandeo_global_dialog());
    TEST_P21_ASSERT(app.active_modal_dialog() == ActiveModalDialog::None);
    TEST_P21_ASSERT(app.last_deformed_scene().origen == cad::ModoOrigenDeformada::ModoPandeoGlobal);
    TEST_P21_ASSERT(app.last_deformed_scene().caso_o_modo_id == 1);
    TEST_P21_ASSERT(!app.last_deformed_scene().barras_deformadas.empty());
}
