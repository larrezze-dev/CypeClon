#include "codes/composite_slabs_joists_beams_engine.hpp"
#include "gui/app_window.hpp"
#include "model/obra.hpp"
#include "model/shells_panels_loads.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

namespace {

void check_p24(bool cond, const char* expr, const char* file, int line) {
    if (!cond) {
        std::cerr << "[FAIL Phase 24] " << file << ":" << line << " -> " << expr << "\n";
        std::exit(1);
    }
}

#define P24_ASSERT(expr) check_p24((expr), #expr, __FILE__, __LINE__)

void init_empty_app_p24(cypeclon::gui::AppWindow& app, const std::string& clave) {
    P24_ASSERT(app.execute_command("Archivo_Nuevo"));
    app.dlg_nueva_obra().set_nombre_fichero(clave);
    P24_ASSERT(app.confirm_dialogo_nueva_obra());
    app.wizard_nueva_obra().set_modo_seleccionado(cypeclon::gui::ModoCreacionNuevaObra::ObraVacia);
    P24_ASSERT(app.confirm_asistente_nueva_obra());
    P24_ASSERT(app.confirm_dialogo_datos_generales());
    P24_ASSERT(app.obra().abierta());
}

// -----------------------------------------------------------------------------
// 1. Fase 24 (A-067): Forjados de Chapa Colaborante (`forchapa.dll`), Fase de
//    Ejecución / Sopandas y Fase Mixta (`EN 1994-1-1 §9` / `SDI C-2017`)
// -----------------------------------------------------------------------------
void test_composite_deck_slabs_shoring_and_tributary_loads() {
    using namespace cypeclon;
    using namespace cypeclon::codes;

    P24_ASSERT(CompositeSlabsJoistsBeamsEngine::catalogo_chapas_colaborantes().size() >= 10);

    ConfiguracionForjadoChapaColaborante cfg{};
    cfg.norma = NormaElementosMixtos::Eurocodigo4_EN1994_1_1;
    cfg.referencia_chapa = "Cofraplus 60 (e=0.88)";
    cfg.espesor_capa_compresion_hc_mm = 62.0;
    cfg.luz_calculo_nervio_m = 2.60;
    cfg.num_vanos_continuos = 2;
    cfg.filas_sopandas_usuario = 0;

    const auto r_corto = CompositeSlabsJoistsBeamsEngine::comprobar_forjado_chapa_colaborante(cfg);
    P24_ASSERT(std::abs(r_corto.canto_total_ht_mm - 120.0) < 1e-6);
    P24_ASSERT(r_corto.peso_propio_total_kn_m2 > 2.00 && r_corto.peso_propio_total_kn_m2 < 3.20);
    P24_ASSERT(!r_corto.necesita_sopandas);
    P24_ASSERT(r_corto.cumple_global);

    // Con luz grande (4.80 m) sin sopandas debe detectar necesidad de sopandas en ejecución; con 2 sopandas cumple ejecución
    cfg.luz_calculo_nervio_m = 4.80;
    const auto r_largo_sin_sop = CompositeSlabsJoistsBeamsEngine::comprobar_forjado_chapa_colaborante(cfg);
    P24_ASSERT(r_largo_sin_sop.necesita_sopandas);
    P24_ASSERT(r_largo_sin_sop.sopandas_minimas_recomendadas >= 1);

    cfg.filas_sopandas_usuario = r_largo_sin_sop.sopandas_minimas_recomendadas;
    cfg.disponer_armadura_positivos = true;
    cfg.diametro_barra_nervio_pos_mm = 12.0;
    const auto r_largo_con_sop = CompositeSlabsJoistsBeamsEngine::comprobar_forjado_chapa_colaborante(cfg);
    P24_ASSERT(r_largo_con_sop.flecha_ejecucion_mm < r_largo_sin_sop.flecha_ejecucion_mm * 0.35);
    P24_ASSERT(r_largo_con_sop.momento_rd_positivo_knm_m > r_largo_sin_sop.momento_rd_positivo_knm_m);
}

// -----------------------------------------------------------------------------
// 2. Fase 24 (A-067): Forjados de Viguetas Metálicas / *Steel Joists* SJI (`viguejst.dll`),
//    Vigas Mixtas con Pernos Nelson (`vgmixta.dll`) y Diálogo Modal Interactivo
// -----------------------------------------------------------------------------
void test_steel_joists_composite_beams_studs_and_dialog() {
    using namespace cypeclon;
    using namespace cypeclon::model;
    using namespace cypeclon::codes;

    P24_ASSERT(CompositeSlabsJoistsBeamsEngine::catalogo_viguetas_y_joists().size() >= 8);
    P24_ASSERT(CompositeSlabsJoistsBeamsEngine::catalogo_pernos_nelson().size() >= 7);

    // 1. Steel Joist SJI 16K5 vs 24K9 para vano de 9.5 m
    ConfiguracionForjadoViguetasJoist cj{};
    cj.referencia_vigueta = "12K3";
    cj.intereje_viguetas_m = 1.00;
    cj.luz_vano_m = 9.00;
    const auto r_12k = CompositeSlabsJoistsBeamsEngine::comprobar_forjado_viguetas_joist(cj, 6.0);
    P24_ASSERT(!r_12k.cumple_global);
    P24_ASSERT(r_12k.perfil_optimo_sugerido != "12K3");

    cj.referencia_vigueta = r_12k.perfil_optimo_sugerido;
    const auto r_opt_j = CompositeSlabsJoistsBeamsEngine::comprobar_forjado_viguetas_joist(cj, 6.0);
    P24_ASSERT(r_opt_j.cumple_global);

    // 2. Viga mixta IPE 330 con pernos Nelson Ø19x100 y chapa grecada perpendicular (k_t < 1.0)
    ConfiguracionVigaMixtaConectores cv{};
    cv.norma = NormaElementosMixtos::Eurocodigo4_EN1994_1_1;
    cv.perfil_metalico = "IPE 330";
    cv.longitud_viga_m = 8.00;
    cv.separacion_longitudinal_pernos_mm = 450.0; // Paso excesivo -> bajo grado de conexión η
    cv.momento_ed_positivo_knm = 245.0;

    const auto rv_escaso = CompositeSlabsJoistsBeamsEngine::comprobar_viga_mixta_conectores(cv);
    P24_ASSERT(rv_escaso.factor_reductor_chapa_kt < 0.90);
    P24_ASSERT(rv_escaso.beff_positivos_mm > 1500.0);

    const auto cv_dim = CompositeSlabsJoistsBeamsEngine::dimensionar_conectores_viga_mixta(cv);
    const auto rv_dim = CompositeSlabsJoistsBeamsEngine::comprobar_viga_mixta_conectores(cv_dim);
    P24_ASSERT(rv_dim.cumple_global);
    P24_ASSERT(rv_dim.grado_conexion_eta >= rv_dim.grado_conexion_minimo_eta_min);
    P24_ASSERT(rv_dim.momento_rd_positivo_mixto_knm >= cv.momento_ed_positivo_knm);

    // 3. Integración completa con AppWindow, Ribbon (`Panyo_ForjadoColaborante` / `Barra_VigaMixta`) y equilibrio de paño
    gui::AppWindow app;
    init_empty_app_p24(app, "Obra_ForjadoMixto_Fase24");
    auto& obra = app.obra_mut();

    const auto n1 = obra.add_nudo({0.0, 0.0, 3.5}, VinculacionExterior::Empotrado);
    const auto n2 = obra.add_nudo({8.0, 0.0, 3.5}, VinculacionExterior::Empotrado);
    const auto n3 = obra.add_nudo({8.0, 5.0, 3.5}, VinculacionExterior::Empotrado);
    const auto n4 = obra.add_nudo({0.0, 5.0, 3.5}, VinculacionExterior::Empotrado);

    const auto b1 = obra.add_barra(n1, n2, "IPE 330", "S275");
    obra.add_barra(n2, n3, "IPE 300", "S275");
    obra.add_barra(n3, n4, "IPE 330", "S275");
    obra.add_barra(n4, n1, "IPE 300", "S275");

    const auto pid = obra.add_panyo({{0.0, 0.0, 3.5}, {8.0, 0.0, 3.5}, {8.0, 5.0, 3.5}, {0.0, 5.0, 3.5}},
                                    {0.0, 1.0, 0.0});

    P24_ASSERT(app.execute_command("Panyo_ForjadoColaborante"));
    P24_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::ForjadosMixtosJoistsYVigasMixtas);

    auto& dlg_m = app.dlg_forjados_mixtos_y_vigas();
    P24_ASSERT(dlg_m.cfg_chapa().panyo_id == pid);
    P24_ASSERT(dlg_m.cfg_viga().barra_id == b1);
    dlg_m.dimensionar_conectores_optimos_viga();
    P24_ASSERT(dlg_m.res_viga().cumple_global);

    // Geometría 3D de grecas y pernos Nelson
    const auto geo3d = CompositeSlabsJoistsBeamsEngine::construir_geometria_3d(
        obra, &dlg_m.cfg_chapa(), nullptr, &dlg_m.cfg_viga());
    P24_ASSERT(!geo3d.segmentos_grecas_y_joists.empty());
    P24_ASSERT(!geo3d.segmentos_pernos_nelson.empty());

    // Confirmar diálogo -> vuelca PP/CM/Q del forjado colaborante al paño en equilibrio estático exacto
    P24_ASSERT(app.confirm_forjados_mixtos_joists_y_vigas_mixtas_dialog());
    P24_ASSERT(!obra.estructura().cargas_superficiales.empty());
    P24_ASSERT(!app.last_exported_payload().empty());

    const auto eq = PanelLoadDistributionEngine::verificar_equilibrio_estatico_reparto(
        *obra.find_panyo(pid),
        obra.estructura().cargas_superficiales,
        obra.estructura().cargas_lineales,
        obra.estructura().barras,
        obra.estructura().nudos);
    P24_ASSERT(eq.en_equilibrio);
}

} // namespace

void run_composite_slabs_joists_beams_phase24_tests() {
    test_composite_deck_slabs_shoring_and_tributary_loads();
    test_steel_joists_composite_beams_studs_and_dialog();
}
