#include "codes/composite_slabs_joists_beams_engine.hpp"
#include "codes/wind_orography_3d_engine.hpp"
#include "model/shells_panels_loads.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iomanip>
#include <numbers>
#include <sstream>

namespace cypeclon::codes {

namespace {

struct SteelBeamGeom {
    double h_mm{300.0};
    double b_mm{150.0};
    double tw_mm{7.1};
    double tf_mm{10.7};
    double area_cm2{53.8};
    double iy_cm4{8356.0};
    double wpl_y_cm3{628.4};
};

// Estima propiedades mecánicas de perfiles en doble T (IPE, HEA, HEB, W) a partir del canto nominal
SteelBeamGeom estimate_steel_beam_geom(std::string_view perfil) noexcept {
    double h = 300.0;
    std::size_t idx = 0;
    while (idx < perfil.size() && !std::isdigit(static_cast<unsigned char>(perfil[idx]))) {
        ++idx;
    }
    if (idx < perfil.size()) {
        try { h = std::stod(std::string(perfil.substr(idx))); } catch (...) { h = 300.0; }
    }
    h = std::clamp(h, 100.0, 1000.0);

    const bool is_heb = (perfil.find("HEB") != std::string::npos || perfil.find("heb") != std::string::npos);
    const bool is_hea = (perfil.find("HEA") != std::string::npos || perfil.find("hea") != std::string::npos);

    SteelBeamGeom g{};
    g.h_mm = h;
    g.b_mm = (is_heb || is_hea) ? std::min(300.0, h) : std::max(55.0, 0.50 * h);
    g.tw_mm = std::max(4.4, (is_heb ? 0.036 : 0.024) * h);
    g.tf_mm = std::max(6.0, (is_heb ? 0.062 : 0.036) * h);

    const double hw = std::max(20.0, g.h_mm - 2.0 * g.tf_mm);
    const double a_mm2 = 2.0 * g.b_mm * g.tf_mm + hw * g.tw_mm;
    const double iy_mm4 = (g.b_mm * std::pow(g.h_mm, 3) - (g.b_mm - g.tw_mm) * std::pow(hw, 3)) / 12.0;
    const double wpl_mm3 = g.b_mm * g.tf_mm * (g.h_mm - g.tf_mm) + 0.25 * g.tw_mm * hw * hw;

    g.area_cm2 = a_mm2 * 1.0e-2;
    g.iy_cm4 = iy_mm4 * 1.0e-4;
    g.wpl_y_cm3 = wpl_mm3 * 1.0e-3;
    return g;
}

std::uint32_t find_or_create_pp_hipotesis(model::Obra& obra) {
    for (const auto& h : obra.estructura().hipotesis) {
        if (h.naturaleza == static_cast<std::uint8_t>(NaturalezaHipotesis::PesoPropio)) {
            return h.id;
        }
    }
    return obra.add_hipotesis_carga("PP", "Peso Propio", static_cast<std::uint8_t>(NaturalezaHipotesis::PesoPropio));
}

std::uint32_t find_or_create_cm_hipotesis(model::Obra& obra) {
    for (const auto& h : obra.estructura().hipotesis) {
        if (h.naturaleza == static_cast<std::uint8_t>(NaturalezaHipotesis::CargasMuertas)) {
            return h.id;
        }
    }
    return obra.add_hipotesis_carga("CM", "Cargas Muertas de Forjado", static_cast<std::uint8_t>(NaturalezaHipotesis::CargasMuertas));
}

std::uint32_t find_or_create_q_hipotesis(model::Obra& obra) {
    for (const auto& h : obra.estructura().hipotesis) {
        if (h.naturaleza == static_cast<std::uint8_t>(NaturalezaHipotesis::SobrecargaUso)) {
            return h.id;
        }
    }
    return obra.add_hipotesis_carga("Q_Forj", "Sobrecarga de Uso en Forjado", static_cast<std::uint8_t>(NaturalezaHipotesis::SobrecargaUso));
}

} // namespace

std::string_view CompositeSlabsJoistsBeamsEngine::nombre_norma(NormaElementosMixtos norma) noexcept {
    switch (norma) {
        case NormaElementosMixtos::Eurocodigo4_EN1994_1_1:
            return "Eurocódigo 4 EN 1994-1-1 / Código Estructural";
        case NormaElementosMixtos::ANSI_AISC_360_22_SDI_SJI:
            return "ANSI/AISC 360-22 Cap. I + SDI C-2017 + SJI 100";
    }
    return "Eurocódigo 4 EN 1994-1-1";
}

const std::vector<ChapaGrecadaCatalogoSpec>& CompositeSlabsJoistsBeamsEngine::catalogo_chapas_colaborantes() {
    static const std::vector<ChapaGrecadaCatalogoSpec> kChapas = {
        {"Europerfil",       "Haircol 59S (e=0.75)",     59.0, 210.0, 102.0,  840.0, 0.75, 320.0,  9.85,  52.4, 15.2, 0.096, 175.0, 0.11},
        {"Europerfil",       "Haircol 59S (e=1.00)",     59.0, 210.0, 102.0,  840.0, 1.00, 320.0, 13.20,  70.8, 20.6, 0.128, 192.0, 0.14},
        {"ArcelorMittal",    "Cofraplus 60 (e=0.75)",    58.0, 207.0, 101.0, 1035.0, 0.75, 350.0,  9.62,  55.1, 16.4, 0.094, 184.0, 0.12},
        {"ArcelorMittal",    "Cofraplus 60 (e=0.88)",    58.0, 207.0, 101.0, 1035.0, 0.88, 350.0, 11.35,  65.2, 19.5, 0.110, 196.0, 0.13},
        {"ArcelorMittal",    "Cofraplus 60 (e=1.00)",    58.0, 207.0, 101.0, 1035.0, 1.00, 350.0, 12.95,  74.6, 22.3, 0.125, 208.0, 0.15},
        {"ArcelorMittal",    "Cofrastra 70 (e=1.00)",    70.0, 183.0, 118.0,  732.0, 1.00, 350.0, 15.10, 108.5, 28.4, 0.146, 225.0, 0.16},
        {"Kingspan ComFlor", "ComFlor 60 (e=0.90)",      60.0, 300.0, 138.0,  600.0, 0.90, 350.0, 11.80,  76.0, 21.8, 0.114, 198.0, 0.14},
        {"Kingspan ComFlor", "ComFlor 80 (e=1.00)",      80.0, 300.0, 135.0,  600.0, 1.00, 350.0, 13.70, 146.0, 33.5, 0.132, 232.0, 0.17},
        {"Hiansa",           "MT-60 Colaborante (e=0.8)",60.0, 212.0, 105.0,  848.0, 0.80, 280.0, 10.40,  58.5, 17.1, 0.101, 172.0, 0.11},
        {"Vulcraft SDI",     "2VLI20 (e=0.91)",          51.0, 305.0, 152.0,  914.0, 0.91, 345.0, 11.40,  51.8, 17.6, 0.109, 190.0, 0.13},
        {"Vulcraft SDI",     "3VLI18 (e=1.20)",          76.0, 305.0, 152.0,  914.0, 1.20, 345.0, 15.60, 142.0, 34.2, 0.149, 235.0, 0.17}
    };
    return kChapas;
}

const ChapaGrecadaCatalogoSpec* CompositeSlabsJoistsBeamsEngine::buscar_chapa_colaborante(std::string_view ref) noexcept {
    for (const auto& c : catalogo_chapas_colaborantes()) {
        if (c.referencia_perfil == ref) return &c;
    }
    return &catalogo_chapas_colaborantes()[3]; // Cofraplus 60 (e=0.88)
}

const std::vector<ViguetaJoistCatalogoSpec>& CompositeSlabsJoistsBeamsEngine::catalogo_viguetas_y_joists() {
    static const std::vector<ViguetaJoistCatalogoSpec> kJoists = {
        {"SJI K-Series",        "10K1",       true,  false, 254.0, 76.0,  7.4,  1580.0,  8.0,  5.2,  17.8, 24.5},
        {"SJI K-Series",        "12K3",       true,  false, 305.0, 76.0,  8.5,  2640.0,  9.5,  6.0,  26.4, 29.0},
        {"SJI K-Series",        "16K5",       true,  false, 406.0, 76.0, 11.2,  6120.0, 12.0,  7.5,  46.8, 38.5},
        {"SJI K-Series",        "20K7",       true,  false, 508.0, 82.0, 13.8, 11850.0, 15.0,  9.0,  73.5, 46.0},
        {"SJI K-Series",        "24K9",       true,  false, 610.0, 89.0, 17.9, 21900.0, 19.0, 11.2, 114.0, 56.5},
        {"SJI LH-Series",       "28LH06",     true,  false, 711.0,102.0, 23.8, 39800.0, 28.0, 15.5, 176.0, 78.0},
        {"Vigueta Laminada",    "IPE 140",    false, false, 140.0, 73.0, 12.9,   541.0,  2.5,  7.6,  24.3,104.0},
        {"Vigueta Laminada",    "IPE 180",    false, false, 180.0, 91.0, 18.8,  1317.0,  4.8, 11.3,  45.8,155.0},
        {"Vigueta Laminada",    "IPE 220",    false, false, 220.0,110.0, 26.2,  2772.0,  9.1, 15.9,  78.5,220.0},
        {"Vigueta Conformada",  "CF-200x2.5", false, true,  200.0, 70.0,  7.6,   895.0,  0.8,  5.0,  24.5, 48.0}
    };
    return kJoists;
}

const ViguetaJoistCatalogoSpec* CompositeSlabsJoistsBeamsEngine::buscar_vigueta_o_joist(std::string_view ref) noexcept {
    for (const auto& v : catalogo_viguetas_y_joists()) {
        if (v.referencia == ref) return &v;
    }
    return &catalogo_viguetas_y_joists()[2]; // 16K5
}

const std::vector<PernoConectorNelsonSpec>& CompositeSlabsJoistsBeamsEngine::catalogo_pernos_nelson() {
    static const std::vector<PernoConectorNelsonSpec> kPernos = {
        {"Ø16x75 (ISO 13918)",  16.0,  75.0, 450.0, 0.15},
        {"Ø16x100 (ISO 13918)", 16.0, 100.0, 450.0, 0.19},
        {"Ø19x100 (ISO 13918)", 19.0, 100.0, 450.0, 0.26},
        {"Ø19x125 (ISO 13918)", 19.0, 125.0, 450.0, 0.31},
        {"Ø19x150 (ISO 13918)", 19.0, 150.0, 450.0, 0.36},
        {"Ø22x100 (ISO 13918)", 22.0, 100.0, 450.0, 0.35},
        {"Ø22x125 (ISO 13918)", 22.0, 125.0, 450.0, 0.42},
        {"Ø22x150 (ISO 13918)", 22.0, 150.0, 500.0, 0.49}
    };
    return kPernos;
}

const PernoConectorNelsonSpec* CompositeSlabsJoistsBeamsEngine::buscar_perno_nelson(std::string_view ref) noexcept {
    for (const auto& p : catalogo_pernos_nelson()) {
        if (p.referencia == ref) return &p;
    }
    return &catalogo_pernos_nelson()[2]; // Ø19x100
}

// ============================================================================
// 1. FORJADO DE CHAPA COLABORANTE (`forchapa.dll`)
// ============================================================================

ResultadoForjadoChapaColaborante CompositeSlabsJoistsBeamsEngine::comprobar_forjado_chapa_colaborante(
    const ConfiguracionForjadoChapaColaborante& cfg
) {
    ResultadoForjadoChapaColaborante res{};
    const auto* chapa = buscar_chapa_colaborante(cfg.referencia_chapa);
    const auto* horm = NormativaEngine::buscar_hormigon(cfg.hormigon_losa);
    const double fck = horm ? horm->fck_mpa : 25.0;
    const double ecm = horm ? horm->ecm_mpa : 31000.0;
    const double gamma_c_peso = 25.0; // Hormigón armado kN/m³

    const double hp_mm = chapa->altura_greca_hp_mm;
    const double hc_mm = std::max(30.0, cfg.espesor_capa_compresion_hc_mm);
    res.canto_total_ht_mm = hp_mm + hc_mm;
    res.cumple_espesor_minimo = (hc_mm >= 50.0); // EN 1994-1-1 §9.2.1.2

    // Volumen de hormigón por m²: capa superior h_c + relleno de grecas (b_0 / intereje) * h_p
    const double fill_ratio = std::clamp(chapa->ancho_medio_nervio_b0_mm / std::max(50.0, chapa->intereje_nervios_mm), 0.35, 0.75);
    res.volumen_hormigon_m3_m2 = (hc_mm + hp_mm * fill_ratio) * 1.0e-3;
    res.peso_propio_total_kn_m2 = chapa->peso_chapa_kn_m2 + gamma_c_peso * res.volumen_hormigon_m3_m2;

    const double L_m = std::max(0.80, cfg.luz_calculo_nervio_m);
    const bool continuo = (cfg.num_vanos_continuos >= 2);

    // --- FASE 1: EJECUCIÓN / HORMIGONADO (`frcpanyo_flecha_en_ejecucion`, `frcpanyo_necesita_sopandas`) ---
    // Sobrecarga de ejecución EN 1991-1-6 / EN 1994-1-1 §9.3.1: q_ejec = 1.50 kN/m²
    const double g_fresco = res.peso_propio_total_kn_m2;
    const double q_ejec = 1.50;
    const double q_ed_ejec = 1.35 * g_fresco + 1.50 * q_ejec;

    auto eval_span_ejec = [&](std::uint32_t n_sop) -> std::pair<double, double> {
        const double L_eff = L_m / static_cast<double>(n_sop + 1);
        const bool cont_ejec = continuo || (n_sop >= 1);
        const double k_m = cont_ejec ? (1.0 / 9.0) : (1.0 / 8.0);
        const double k_f = cont_ejec ? (2.60 / 384.0) : (5.0 / 384.0);
        const double m_ed = k_m * q_ed_ejec * L_eff * L_eff;
        // Flecha bajo peso propio de chapa + hormigón fresco (EN 1994-1-1 §9.6(2): <= min(L/180, 20 mm))
        const double ei_chapa_knm2 = 210000.0e3 * (chapa->inercia_chapa_cm4_m * 1.0e-8);
        const double flecha_mm = (k_f * g_fresco * std::pow(L_eff, 4) / std::max(1.0, ei_chapa_knm2)) * 1000.0;
        return {m_ed, flecha_mm};
    };

    const double gamma_m0 = 1.00;
    res.momento_rd_chapa_knm_m = (chapa->w_elastico_chapa_cm3_m * 1.0e-6) * (chapa->fy_chapa_mpa * 1.0e3) / gamma_m0;

    const auto [m_nosop, f_nosop] = eval_span_ejec(0);
    const double lim_ejec_nosop = std::min(20.0, (L_m * 1000.0) / 180.0);
    res.necesita_sopandas = (m_nosop > res.momento_rd_chapa_knm_m || f_nosop > lim_ejec_nosop);

    res.sopandas_minimas_recomendadas = 0;
    if (res.necesita_sopandas) {
        for (std::uint32_t ns = 1; ns <= 3; ++ns) {
            const auto [ms, fs] = eval_span_ejec(ns);
            const double lim_s = std::min(20.0, ((L_m / (ns + 1)) * 1000.0) / 180.0);
            if (ms <= res.momento_rd_chapa_knm_m && fs <= lim_s) {
                res.sopandas_minimas_recomendadas = ns;
                break;
            }
            res.sopandas_minimas_recomendadas = ns;
        }
    }

    const auto [m_act_ej, f_act_ej] = eval_span_ejec(cfg.filas_sopandas_usuario);
    res.momento_ed_ejecucion_knm_m = m_act_ej;
    res.flecha_ejecucion_mm = f_act_ej;
    res.flecha_limite_ejecucion_mm = std::min(20.0, ((L_m / (cfg.filas_sopandas_usuario + 1)) * 1000.0) / 180.0);

    // --- FASE 2: ESTADO MIXTO DEFINITIVO (`EN 1994-1-1 §9.7` / `SDI C-2017`) ---
    const double g_tot = res.peso_propio_total_kn_m2 + std::max(0.0, cfg.cargas_muertas_adicionales_kn_m2);
    const double q_uso = std::max(0.0, cfg.sobrecarga_uso_kn_m2);
    const double q_elu = (cfg.norma == NormaElementosMixtos::ANSI_AISC_360_22_SDI_SJI)
                             ? (1.20 * g_tot + 1.60 * q_uso)
                             : (1.35 * g_tot + 1.50 * q_uso);

    res.momento_ed_positivo_knm_m = (continuo ? (1.0 / 11.0) : (1.0 / 8.0)) * q_elu * L_m * L_m;
    res.momento_ed_negativo_knm_m = continuo ? ((1.0 / 9.0) * q_elu * L_m * L_m) : 0.0;
    res.cortante_ed_kn_m = (continuo ? 0.60 : 0.50) * q_elu * L_m;

    const double fcd = 0.85 * fck / 1.50; // MPa
    const double fyd_s = 500.0 / 1.15;    // B500S MPa
    const double dp_mm = res.canto_total_ht_mm - 0.5 * hp_mm; // Canto útil al CDG de la chapa

    // Área de armadura adicional de positivos en nervios por metro de ancho (`frcarm_*`)
    double as_pos_mm2_m = 0.0;
    if (cfg.disponer_armadura_positivos) {
        const double area_1b = std::numbers::pi * 0.25 * cfg.diametro_barra_nervio_pos_mm * cfg.diametro_barra_nervio_pos_mm;
        as_pos_mm2_m = area_1b * (1000.0 / std::max(100.0, chapa->intereje_nervios_mm));
    }

    // Tracción máxima de la chapa colaborante + armadura pasiva de positivos
    const double nc_chapa_kn = cfg.con_accion_colaborante
                                   ? ((chapa->area_eficaz_chapa_cm2_m * 100.0) * chapa->fy_chapa_mpa * 1.0e-3)
                                   : 0.0;
    const double ns_pos_kn = as_pos_mm2_m * fyd_s * 1.0e-3;
    const double n_trac_pos_kn = nc_chapa_kn + ns_pos_kn;
    const double x_pl_mm = std::min(hc_mm, (n_trac_pos_kn * 1.0e3) / std::max(1.0, 1000.0 * fcd));
    const double z_pos_m = std::max(0.03, (dp_mm - 0.5 * x_pl_mm) * 1.0e-3);
    res.momento_rd_positivo_knm_m = n_trac_pos_kn * z_pos_m * (cfg.extremos_anclados_con_pernos ? 1.08 : 1.00);

    // Resistencia a momento negativo sobre apoyos con armadura superior (`frcpanyo_error_dimensionando_negativos`)
    const double area_1neg = std::numbers::pi * 0.25 * cfg.diametro_negativos_mm * cfg.diametro_negativos_mm;
    const double as_neg_mm2_m = area_1neg * (100.0 / std::max(5.0, cfg.separacion_negativos_cm));
    const double ns_neg_kn = as_neg_mm2_m * fyd_s * 1.0e-3;
    const double d_neg_mm = res.canto_total_ht_mm - 25.0;
    const double b_nervios_m = fill_ratio * 1000.0; // Ancho comprimido inferior en los nervios
    const double x_neg_mm = std::min(hp_mm, (ns_neg_kn * 1.0e3) / std::max(1.0, b_nervios_m * fcd));
    res.momento_rd_negativo_knm_m = ns_neg_kn * std::max(0.03, (d_neg_mm - 0.5 * x_neg_mm) * 1.0e-3);

    // Resistencia a rasante longitudinal V_l,Rd por el método m-k (EN 1994-1-1 §9.7.3 Ec. 9.8)
    const double ls_shear_mm = 250.0 * L_m; // L / 4 en mm
    const double ap_mm2_m = chapa->area_eficaz_chapa_cm2_m * 100.0;
    const double gamma_vs = 1.25;
    double vl_rd_n_m = 1000.0 * dp_mm *
                       ((chapa->coef_rasante_m_n_mm2 * ap_mm2_m) / std::max(1.0, 1000.0 * ls_shear_mm) +
                        chapa->coef_rasante_k_n_mm2) /
                       gamma_vs;
    if (cfg.extremos_anclados_con_pernos) {
        vl_rd_n_m *= 1.35; // Contribución del anclaje extremo con pernos EN 1994-1-1 §9.7.4
    }
    res.rasante_longitudinal_vl_rd_kn_m = vl_rd_n_m * 1.0e-3;

    // Cortante vertical V_v,Rd (EN 1994-1-1 §9.7.5 / EN 1992-1-1 §6.2.2)
    const double k_size = std::min(2.0, 1.0 + std::sqrt(200.0 / std::max(50.0, dp_mm)));
    const double rho_l = std::min(0.02, (ap_mm2_m + as_pos_mm2_m) / (b_nervios_m * dp_mm));
    res.cortante_vertical_vv_rd_kn_m =
        (0.12 * k_size * std::cbrt(100.0 * rho_l * fck) * b_nervios_m * dp_mm) * 1.0e-3;

    // Rigidez homogeneizada media (media de sección bruta y fisurada EN 1994-1-1 §9.8.2) y flecha activa ELS
    const double n_eq = 210000.0 / std::max(15000.0, 0.5 * ecm); // Coeficiente de equivalencia mixto
    const double ic_bruta_cm4_m = (100.0 * std::pow(hc_mm * 0.1, 3)) / 12.0 +
                                  (100.0 * (hc_mm * 0.1)) * std::pow(0.5 * hp_mm * 0.1, 2);
    res.inercia_homogeneizada_cm4_m = chapa->inercia_chapa_cm4_m + (ic_bruta_cm4_m / n_eq) * 0.75;
    res.inercia_torsion_j_cm4_m = 0.35 * res.inercia_homogeneizada_cm4_m;
    res.area_cortante_z_cm2_m = (b_nervios_m * 0.1) * (dp_mm * 0.1) / n_eq;

    const double ei_mix_knm2 = 210000.0e3 * (res.inercia_homogeneizada_cm4_m * 1.0e-8);
    const double q_activa = std::max(0.0, cfg.cargas_muertas_adicionales_kn_m2) + q_uso;
    const double k_f_mix = continuo ? (2.40 / 384.0) : (5.0 / 384.0);
    res.flecha_activa_servicio_mm = (k_f_mix * q_activa * std::pow(L_m, 4) / std::max(1.0, ei_mix_knm2)) * 1000.0;
    res.flecha_limite_servicio_mm = (L_m * 1000.0) / 250.0;

    // Aprovechamiento envolvente
    const double u_ejec_m = res.momento_ed_ejecucion_knm_m / std::max(0.1, res.momento_rd_chapa_knm_m);
    const double u_ejec_f = res.flecha_ejecucion_mm / std::max(0.5, res.flecha_limite_ejecucion_mm);
    const double u_pos    = res.momento_ed_positivo_knm_m / std::max(0.1, res.momento_rd_positivo_knm_m);
    const double u_neg    = continuo ? (res.momento_ed_negativo_knm_m / std::max(0.1, res.momento_rd_negativo_knm_m)) : 0.0;
    const double u_ras    = res.cortante_ed_kn_m / std::max(0.1, std::min(res.rasante_longitudinal_vl_rd_kn_m, res.cortante_vertical_vv_rd_kn_m));
    const double u_els    = res.flecha_activa_servicio_mm / std::max(0.5, res.flecha_limite_servicio_mm);

    res.aprovechamiento_maximo = std::max({u_ejec_m, u_ejec_f, u_pos, u_neg, u_ras, u_els});
    res.cumple_global = res.cumple_espesor_minimo && (res.aprovechamiento_maximo <= 1.001);

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1)
        << chapa->referencia_perfil << " (ht=" << res.canto_total_ht_mm << " mm, g="
        << std::setprecision(2) << res.peso_propio_total_kn_m2 << " kN/m²): "
        << (res.cumple_global ? "CUMPLE" : "NO CUMPLE")
        << " (η=" << std::setprecision(1) << (res.aprovechamiento_maximo * 100.0) << "%";
    if (res.necesita_sopandas && cfg.filas_sopandas_usuario == 0) {
        oss << ", requiere " << res.sopandas_minimas_recomendadas << " sopanda(s) en ejecución";
    }
    oss << ")";
    res.resumen_estado = oss.str();
    return res;
}

void CompositeSlabsJoistsBeamsEngine::aplicar_forjado_chapa_a_panyo_obra(
    model::Obra& obra,
    const ConfiguracionForjadoChapaColaborante& cfg,
    const ResultadoForjadoChapaColaborante& res
) {
    if (cfg.panyo_id == 0 || !obra.find_panyo(cfg.panyo_id)) return;

    auto& est = obra.estructura_mut();
    est.cargas_superficiales.erase(
        std::remove_if(est.cargas_superficiales.begin(), est.cargas_superficiales.end(),
                       [&](const model::CargaSuperficialPanyo& c) {
                           return c.panyo_id == cfg.panyo_id && c.descripcion_zona.find("[ForjChapa]") != std::string::npos;
                       }),
        est.cargas_superficiales.end());

    const auto emit_unif = [&](std::uint32_t hid, double q_kn_m2, const std::string& tag) {
        if (q_kn_m2 <= 1e-5) return;
        model::CargaSuperficialPanyo cs{};
        cs.id = est.next_carga_sup_id++;
        cs.panyo_id = cfg.panyo_id;
        cs.hipotesis_id = hid;
        cs.valor_kn_m2 = q_kn_m2;
        cs.direccion = {0.0, 0.0, -1.0};
        cs.sistema_ejes = model::SistemaEjesCarga::Generales;
        cs.ambito = model::AmbitoCargaSuperficial::TodoElPanyo;
        cs.descripcion_zona = "[ForjChapa] " + tag;
        est.cargas_superficiales.push_back(std::move(cs));
    };

    emit_unif(find_or_create_pp_hipotesis(obra), res.peso_propio_total_kn_m2, cfg.referencia_chapa + " Peso Propio");
    emit_unif(find_or_create_cm_hipotesis(obra), cfg.cargas_muertas_adicionales_kn_m2, "Solado y Tabiquería");
    emit_unif(find_or_create_q_hipotesis(obra),  cfg.sobrecarga_uso_kn_m2, "Sobrecarga de Uso");
    obra.actualizar_reparto_cargas_panyos_a_barras();
}

// ============================================================================
// 2. FORJADO DE VIGUETAS METÁLICAS Y *STEEL JOISTS* SJI (`viguejst.dll`)
// ============================================================================

ResultadoForjadoViguetasJoist CompositeSlabsJoistsBeamsEngine::comprobar_forjado_viguetas_joist(
    const ConfiguracionForjadoViguetasJoist& cfg,
    double ancho_transversal_panyo_m
) {
    ResultadoForjadoViguetasJoist res{};
    const auto* jst = buscar_vigueta_o_joist(cfg.referencia_vigueta);

    const double sep_m = std::clamp(cfg.intereje_viguetas_m, 0.30, 3.00);
    const double hc_mm = std::max(40.0, cfg.espesor_losa_superior_hc_mm);
    const double L_m = std::max(1.50, cfg.luz_vano_m);

    res.canto_total_mm = jst->canto_vigueta_mm + hc_mm;
    res.volumen_hormigon_m3_m2 = hc_mm * 1.0e-3;
    const double peso_losa_kn_m2 = 25.0 * res.volumen_hormigon_m3_m2 + 0.09; // Losa + encofrado ligero
    const double peso_joist_kn_m2 = (jst->peso_lineal_kg_m * 0.00980665) / sep_m;
    res.peso_propio_total_kn_m2 = peso_losa_kn_m2 + peso_joist_kn_m2;
    res.num_viguetas_en_panyo = std::max<std::uint32_t>(2u, static_cast<std::uint32_t>(std::floor(ancho_transversal_panyo_m / sep_m)) + 1u);

    const double g_tot = res.peso_propio_total_kn_m2 + std::max(0.0, cfg.cargas_muertas_adicionales_kn_m2);
    const double q_uso = std::max(0.0, cfg.sobrecarga_uso_kn_m2);
    const double q_elu_m2 = (cfg.norma == NormaElementosMixtos::ANSI_AISC_360_22_SDI_SJI)
                                ? (1.20 * g_tot + 1.60 * q_uso)
                                : (1.35 * g_tot + 1.50 * q_uso);

    const double q_elu_lin = q_elu_m2 * sep_m;
    res.momento_ed_por_vigueta_knm = 0.125 * q_elu_lin * L_m * L_m;
    res.cortante_ed_por_vigueta_kn = 0.50 * q_elu_lin * L_m;
    res.momento_rd_vigueta_knm = jst->momento_ultimo_rd_knm;
    res.cortante_rd_vigueta_kn = jst->cortante_ultimo_rd_kn;

    // En celosías Open-Web Steel Joist SJI §4.5 se aplica factor 1.15 por deformación de cortante de diagonales
    const double shear_def_factor = jst->es_celosia_joist_sji ? 1.15 : 1.00;
    const double ei_knm2 = 200000.0e3 * (jst->inercia_x_cm4 * 1.0e-8);
    res.flecha_sobrecarga_mm = shear_def_factor * ((5.0 / 384.0) * (q_uso * sep_m) * std::pow(L_m, 4) / std::max(1.0, ei_knm2)) * 1000.0;
    res.flecha_total_mm = shear_def_factor * ((5.0 / 384.0) * ((g_tot + q_uso) * sep_m) * std::pow(L_m, 4) / std::max(1.0, ei_knm2)) * 1000.0;

    const double u_m = res.momento_ed_por_vigueta_knm / std::max(0.1, res.momento_rd_vigueta_knm);
    const double u_v = res.cortante_ed_por_vigueta_kn / std::max(0.1, res.cortante_rd_vigueta_kn);
    const double u_fl = res.flecha_sobrecarga_mm / ((L_m * 1000.0) / 360.0);
    const double u_ft = res.flecha_total_mm / ((L_m * 1000.0) / 240.0);

    res.aprovechamiento_maximo = std::max({u_m, u_v, u_fl, u_ft});
    res.cumple_global = (res.aprovechamiento_maximo <= 1.001);

    // Buscar el perfil más ligero del catálogo de la misma tipología que cumpla
    res.perfil_optimo_sugerido = jst->referencia;
    for (const auto& cand : catalogo_viguetas_y_joists()) {
        if (cand.es_celosia_joist_sji != jst->es_celosia_joist_sji) continue;
        if (cand.momento_ultimo_rd_knm >= res.momento_ed_por_vigueta_knm &&
            cand.cortante_ultimo_rd_kn >= res.cortante_ed_por_vigueta_kn) {
            const double ei_c = 200000.0e3 * (cand.inercia_x_cm4 * 1.0e-8);
            const double fl_c = (cand.es_celosia_joist_sji ? 1.15 : 1.0) *
                                ((5.0 / 384.0) * (q_uso * sep_m) * std::pow(L_m, 4) / std::max(1.0, ei_c)) * 1000.0;
            if (fl_c <= (L_m * 1000.0) / 360.0) {
                res.perfil_optimo_sugerido = cand.referencia;
                break;
            }
        }
    }

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1)
        << jst->referencia << " c/" << std::setprecision(2) << sep_m << " m (g="
        << res.peso_propio_total_kn_m2 << " kN/m²): "
        << (res.cumple_global ? "CUMPLE" : "NO CUMPLE")
        << " (η=" << std::setprecision(1) << (res.aprovechamiento_maximo * 100.0) << "%, óptimo: "
        << res.perfil_optimo_sugerido << ")";
    res.resumen_estado = oss.str();
    return res;
}

void CompositeSlabsJoistsBeamsEngine::aplicar_forjado_joist_a_panyo_obra(
    model::Obra& obra,
    const ConfiguracionForjadoViguetasJoist& cfg,
    const ResultadoForjadoViguetasJoist& res
) {
    if (cfg.panyo_id == 0 || !obra.find_panyo(cfg.panyo_id)) return;

    auto& est = obra.estructura_mut();
    est.cargas_superficiales.erase(
        std::remove_if(est.cargas_superficiales.begin(), est.cargas_superficiales.end(),
                       [&](const model::CargaSuperficialPanyo& c) {
                           return c.panyo_id == cfg.panyo_id && c.descripcion_zona.find("[SteelJoist]") != std::string::npos;
                       }),
        est.cargas_superficiales.end());

    const auto emit_unif = [&](std::uint32_t hid, double q_kn_m2, const std::string& tag) {
        if (q_kn_m2 <= 1e-5) return;
        model::CargaSuperficialPanyo cs{};
        cs.id = est.next_carga_sup_id++;
        cs.panyo_id = cfg.panyo_id;
        cs.hipotesis_id = hid;
        cs.valor_kn_m2 = q_kn_m2;
        cs.direccion = {0.0, 0.0, -1.0};
        cs.sistema_ejes = model::SistemaEjesCarga::Generales;
        cs.ambito = model::AmbitoCargaSuperficial::TodoElPanyo;
        cs.descripcion_zona = "[SteelJoist] " + tag;
        est.cargas_superficiales.push_back(std::move(cs));
    };

    emit_unif(find_or_create_pp_hipotesis(obra), res.peso_propio_total_kn_m2, cfg.referencia_vigueta + " + Losa");
    emit_unif(find_or_create_cm_hipotesis(obra), cfg.cargas_muertas_adicionales_kn_m2, "Solado y Instalaciones");
    emit_unif(find_or_create_q_hipotesis(obra),  cfg.sobrecarga_uso_kn_m2, "Sobrecarga de Uso");
    obra.actualizar_reparto_cargas_panyos_a_barras();
}

// ============================================================================
// 3. VIGAS MIXTAS ACERO-HORMIGÓN CON PERNOS CONECTORES NELSON (`vgmixta.dll`)
// ============================================================================

ResultadoVigaMixtaConectores CompositeSlabsJoistsBeamsEngine::comprobar_viga_mixta_conectores(
    const ConfiguracionVigaMixtaConectores& cfg
) {
    ResultadoVigaMixtaConectores res{};
    const auto bg = estimate_steel_beam_geom(cfg.perfil_metalico);
    const auto* acero = NormativaEngine::buscar_acero_estructural(cfg.acero_perfil);
    const auto* horm = NormativaEngine::buscar_hormigon(cfg.hormigon_losa);
    const auto* perno = buscar_perno_nelson(cfg.referencia_perno);

    const double fy = acero ? acero->fy_nominal_mpa : 275.0;
    const double fck = horm ? horm->fck_mpa : 25.0;
    const double ecm = horm ? horm->ecm_mpa : 31000.0;
    const double L_mm = std::max(1500.0, cfg.longitud_viga_m * 1000.0);

    // 1. Anchos efectivos b_eff (EN 1994-1-1 §5.4.1.2 / AISC 360 §I3.1a)
    const double Le_pos = (cfg.norma == NormaElementosMixtos::ANSI_AISC_360_22_SDI_SJI) ? L_mm : (0.85 * L_mm);
    const double Le_neg = 0.25 * (2.0 * L_mm);
    const double b1_mm = 500.0 * std::max(0.20, cfg.separacion_izq_m);
    const double b2_mm = cfg.es_viga_borde_un_lado ? 0.0 : (500.0 * std::max(0.20, cfg.separacion_der_m));
    const double b0_sup = std::min(bg.b_mm, 120.0);

    res.beff_positivos_mm = b0_sup + std::min(Le_pos / 8.0, b1_mm) +
                            (cfg.es_viga_borde_un_lado ? 0.0 : std::min(Le_pos / 8.0, b2_mm));
    res.beff_negativos_mm = b0_sup + std::min(Le_neg / 8.0, b1_mm) +
                            (cfg.es_viga_borde_un_lado ? 0.0 : std::min(Le_neg / 8.0, b2_mm));

    // 2. Resistencia de un perno conector con cabeza P_Rd / Q_n y factor reductor de chapa grecada k_t / k_l
    const double d = perno->diametro_vastago_d_mm;
    const double hsc = perno->altura_total_hsc_mm;
    const double hp = (cfg.orientacion_chapa == OrientacionChapaSobreViga::LosaMacizaSinChapa)
                          ? 0.0
                          : std::max(0.0, cfg.altura_greca_chapa_hp_mm);
    const double hc = std::max(40.0, cfg.canto_total_losa_ht_mm - hp);

    double kt = 1.0;
    if (hp > 1.0 && cfg.orientacion_chapa == OrientacionChapaSobreViga::GrecasPerpendicularesAViga) {
        // EN 1994-1-1 §6.6.4.2 Ec. 6.23: k_t = (0.7 / sqrt(n_r)) * (b_0 / h_p) * (h_sc / h_p - 1) <= k_t,max
        const double nr = static_cast<double>(std::clamp<std::uint32_t>(cfg.pernos_por_nervio_o_fila, 1u, 2u));
        const double kt_max = (nr == 1.0) ? 0.85 : 0.70;
        const double hsc_eff = std::max(hp + 15.0, hsc);
        kt = std::clamp((0.70 / std::sqrt(nr)) * (cfg.ancho_medio_nervio_b0_mm / hp) * ((hsc_eff / hp) - 1.0), 0.35, kt_max);
    } else if (hp > 1.0 && cfg.orientacion_chapa == OrientacionChapaSobreViga::GrecasParalelasAViga) {
        // EN 1994-1-1 §6.6.4.1 Ec. 6.22: k_l = 0.6 * (b_0 / h_p) * (h_sc / h_p - 1) <= 1.0
        const double hsc_eff = std::max(hp + 15.0, hsc);
        kt = std::clamp(0.60 * (cfg.ancho_medio_nervio_b0_mm / hp) * ((hsc_eff / hp) - 1.0), 0.45, 1.00);
    }
    res.factor_reductor_chapa_kt = kt;

    const double area_stud_mm2 = std::numbers::pi * 0.25 * d * d;
    if (cfg.norma == NormaElementosMixtos::ANSI_AISC_360_22_SDI_SJI) {
        // AISC 360-22 §I8.2a Ec. I8-1: Q_n = 0.5 * A_sa * sqrt(f'_c * E_c) <= R_g * R_p * A_sa * F_u
        const double q_conc_n = 0.50 * area_stud_mm2 * std::sqrt(fck * ecm);
        const double q_steel_n = kt * area_stud_mm2 * perno->fu_mpa;
        res.resistencia_un_perno_prd_kn = std::min(q_conc_n, q_steel_n) * 1.0e-3;
    } else {
        // EN 1994-1-1 §6.6.3.1 Ec. 6.18 / 6.19 (γ_V = 1.25)
        const double h_over_d = hsc / std::max(10.0, d);
        const double alpha_stud = (h_over_d >= 4.0) ? 1.0 : std::max(0.5, 0.20 * (h_over_d + 1.0));
        const double gamma_v = 1.25;
        const double prd_1_n = (0.80 * perno->fu_mpa * area_stud_mm2) / gamma_v;
        const double prd_2_n = (0.29 * alpha_stud * d * d * std::sqrt(fck * ecm)) / gamma_v;
        res.resistencia_un_perno_prd_kn = kt * std::min(prd_1_n, prd_2_n) * 1.0e-3;
    }

    // 3. Número de pernos dispuestos, rasante longitudinal y grado de conexión parcial η (EN 1994-1-1 §6.2.1.3)
    const double paso_mm = std::clamp(cfg.separacion_longitudinal_pernos_mm, 75.0, 600.0);
    const std::uint32_t filas_media_luz = std::max<std::uint32_t>(2u, static_cast<std::uint32_t>(std::floor((0.5 * L_mm) / paso_mm)));
    const std::uint32_t n_media_luz = filas_media_luz * std::max<std::uint32_t>(1u, cfg.pernos_por_nervio_o_fila);
    res.num_pernos_dispuestos_total = 2u * n_media_luz;
    res.peso_total_pernos_kg = static_cast<double>(res.num_pernos_dispuestos_total) * perno->peso_unitario_kg;

    const double gamma_m0 = (cfg.norma == NormaElementosMixtos::ANSI_AISC_360_22_SDI_SJI) ? (1.0 / 0.90) : 1.00;
    const double fyd = fy / gamma_m0;
    const double fcd = (cfg.norma == NormaElementosMixtos::ANSI_AISC_360_22_SDI_SJI) ? (0.85 * fck * 0.90) : (0.85 * fck / 1.50);

    const double n_pl_a_kn = (bg.area_cm2 * 100.0) * fyd * 1.0e-3;
    const double n_cf_kn   = res.beff_positivos_mm * hc * fcd * 1.0e-3;
    res.rasante_necesario_positivos_vl_kn = std::min(n_pl_a_kn, n_cf_kn);
    res.rasante_necesario_negativos_vl_kn = (cfg.area_armadura_negativos_cm2 * 100.0) * (500.0 / 1.15) * 1.0e-3;

    res.num_pernos_conexion_completa = std::max<std::uint32_t>(
        2u, static_cast<std::uint32_t>(std::ceil(res.rasante_necesario_positivos_vl_kn / std::max(1.0, res.resistencia_un_perno_prd_kn))) * 2u);

    const double n_c_disp_kn = std::min(res.rasante_necesario_positivos_vl_kn,
                                        static_cast<double>(n_media_luz) * res.resistencia_un_perno_prd_kn);
    res.grado_conexion_eta = std::min(1.0, n_c_disp_kn / std::max(1.0, res.rasante_necesario_positivos_vl_kn));

    // Grado mínimo de conexión parcial EN 1994-1-1 §6.6.1.2 Ec. 6.12 (L_e <= 25 m)
    const double Le_m = cfg.longitud_viga_m;
    res.grado_conexion_minimo_eta_min = std::max(0.40, 1.0 - (355.0 / std::max(235.0, fy)) * (0.75 - 0.03 * std::min(25.0, Le_m)));

    // 4. Momento resistente positivo con conexión completa o interpolación lineal de conexión parcial (Ec. 6.10)
    const double m_pl_a_knm = (bg.wpl_y_cm3 * 1.0e-6) * (fyd * 1.0e3);
    const double z_full_m = (0.5 * bg.h_mm + hp + hc - 0.5 * hc * (res.rasante_necesario_positivos_vl_kn / std::max(1.0, n_cf_kn))) * 1.0e-3;
    const double m_pl_full_knm = std::max(m_pl_a_knm, std::min(n_pl_a_kn, n_cf_kn) * z_full_m +
                                          0.5 * std::max(0.0, n_pl_a_kn - n_cf_kn) * (0.35 * bg.h_mm * 1.0e-3));
    res.momento_rd_positivo_mixto_knm = m_pl_a_knm + res.grado_conexion_eta * (m_pl_full_knm - m_pl_a_knm);

    // Momento resistente negativo (perfil metálico + armadura longitudinal traccionada en b_eff,neg)
    const double z_neg_m = (0.5 * bg.h_mm + hp + hc - 25.0) * 1.0e-3;
    res.momento_rd_negativo_mixto_knm = m_pl_a_knm + 0.65 * res.rasante_necesario_negativos_vl_kn * z_neg_m;

    // Cortante plástico del alma metálica
    const double av_mm2 = std::max(100.0, bg.h_mm * bg.tw_mm);
    res.cortante_plastico_alma_vrd_kn = (av_mm2 * (fyd / std::sqrt(3.0))) * 1.0e-3;

    // 5. Inercia elástica homogeneizada y flecha de servicio ELS
    const double n_mod = 210000.0 / std::max(15000.0, 0.5 * ecm);
    const double ac_eq_cm2 = (res.beff_positivos_mm * hc * 1.0e-2) / n_mod;
    const double za_mm = 0.5 * bg.h_mm;
    const double zc_mm = bg.h_mm + hp + 0.5 * hc;
    res.coord_z_cdg_elastico_mm = (bg.area_cm2 * za_mm + ac_eq_cm2 * zc_mm) / std::max(1.0, bg.area_cm2 + ac_eq_cm2);

    const double ic_eq_cm4 = ((res.beff_positivos_mm * 0.1) * std::pow(hc * 0.1, 3) / 12.0) / n_mod;
    const double i_full_cm4 = bg.iy_cm4 + ic_eq_cm4 +
                              bg.area_cm2 * std::pow((res.coord_z_cdg_elastico_mm - za_mm) * 0.1, 2) +
                              ac_eq_cm2 * std::pow((zc_mm - res.coord_z_cdg_elastico_mm) * 0.1, 2);
    // Ajuste por deslizamiento flexible con conexión parcial EN 1994-1-1 §7.3.1
    res.inercia_mixta_homogeneizada_cm4 = bg.iy_cm4 + std::sqrt(res.grado_conexion_eta) * (i_full_cm4 - bg.iy_cm4);

    const double ei_mix_knm2 = 210000.0e3 * (res.inercia_mixta_homogeneizada_cm4 * 1.0e-8);
    res.flecha_servicio_mixta_mm = ((5.0 / 384.0) * std::max(0.0, cfg.carga_servicio_els_kn_m) * std::pow(Le_m, 4) / std::max(1.0, ei_mix_knm2)) * 1000.0;
    res.flecha_limite_mm = L_mm / 300.0;

    // 6. Comprobaciones globales
    const double u_mpos = cfg.momento_ed_positivo_knm / std::max(0.1, res.momento_rd_positivo_mixto_knm);
    const double u_mneg = (cfg.momento_ed_negativo_knm > 0.0)
                              ? (cfg.momento_ed_negativo_knm / std::max(0.1, res.momento_rd_negativo_mixto_knm))
                              : 0.0;
    const double u_v    = cfg.cortante_ed_kn / std::max(0.1, res.cortante_plastico_alma_vrd_kn);
    const double u_eta  = res.grado_conexion_minimo_eta_min / std::max(0.05, res.grado_conexion_eta);
    const double u_els  = res.flecha_servicio_mixta_mm / std::max(0.5, res.flecha_limite_mm);

    res.aprovechamiento_flexion = std::max(u_mpos, u_mneg);
    res.aprovechamiento_pernos = u_eta;
    res.aprovechamiento_maximo = std::max({res.aprovechamiento_flexion, u_v, u_eta, u_els});
    res.cumple_pernos = (res.grado_conexion_eta + 1e-4 >= res.grado_conexion_minimo_eta_min);
    res.cumple_global = res.cumple_pernos && (res.aprovechamiento_maximo <= 1.001);

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1)
        << cfg.perfil_metalico << " + " << res.num_pernos_dispuestos_total << " " << perno->referencia
        << " (beff=" << std::setprecision(0) << res.beff_positivos_mm << " mm, η_con="
        << std::setprecision(2) << res.grado_conexion_eta << "): "
        << (res.cumple_global ? "CUMPLE" : "NO CUMPLE")
        << " (" << std::setprecision(1) << (res.aprovechamiento_maximo * 100.0) << "%)";
    res.resumen_estado = oss.str();
    return res;
}

ConfiguracionVigaMixtaConectores CompositeSlabsJoistsBeamsEngine::dimensionar_conectores_viga_mixta(
    const ConfiguracionVigaMixtaConectores& cfg_inicial
) {
    ConfiguracionVigaMixtaConectores best = cfg_inicial;
    // Probar pasos decrecientes (300, 250, 200, 150, 120, 100 mm) y n_r = 1 o 2 hasta lograr cumplimiento con mínimo número de pernos
    const double pasos_mm[] = {300.0, 250.0, 200.0, 150.0, 125.0, 100.0};
    for (std::uint32_t nr : {1u, 2u}) {
        for (double paso : pasos_mm) {
            ConfiguracionVigaMixtaConectores cand = cfg_inicial;
            cand.pernos_por_nervio_o_fila = nr;
            cand.separacion_longitudinal_pernos_mm = paso;
            const auto r = comprobar_viga_mixta_conectores(cand);
            if (r.cumple_global) {
                return cand;
            }
            best = cand;
        }
    }
    return best;
}

Geometria3dElementosMixtos CompositeSlabsJoistsBeamsEngine::construir_geometria_3d(
    const model::Obra& obra,
    const ConfiguracionForjadoChapaColaborante* cfg_chapa_opt,
    const ConfiguracionForjadoViguetasJoist* cfg_joist_opt,
    const ConfiguracionVigaMixtaConectores* cfg_viga_opt
) {
    Geometria3dElementosMixtos geo{};

    auto add_rib_lines_on_panyo = [&](std::uint32_t pid, double spacing_m) {
        const auto* pan = obra.find_panyo(pid);
        if (!pan || pan->vertices.size() < 3) return;
        core::BBox3d box;
        for (const auto& v : pan->vertices) box.expand(v);
        core::Vec3d dir = pan->direccion_reparto;
        if (dir.norm_sq() < 1e-8) dir = {1.0, 0.0, 0.0};
        else dir = dir.normalized();
        core::Vec3d perp = core::Vec3d{0.0, 0.0, 1.0}.cross(dir);
        if (perp.norm_sq() < 1e-8) perp = {0.0, 1.0, 0.0};
        else perp = perp.normalized();

        const core::Vec3d center = 0.5 * (box.min_pt + box.max_pt);
        const double half_w = 0.5 * (box.max_pt - box.min_pt).norm();
        const double step = std::max(0.25, spacing_m);
        for (double s = -half_w; s <= half_w; s += step) {
            const core::Vec3d base = center + perp * s;
            const auto clipped = WindOrography3dEngine::recortar_poligono_semiespacio_3d(
                WindOrography3dEngine::recortar_poligono_semiespacio_3d(pan->vertices, base, perp, 0.02, true),
                base, perp, -0.02, false);
            if (clipped.size() >= 2) {
                geo.segmentos_grecas_y_joists.push_back({clipped.front(), clipped.back()});
            }
        }
    };

    if (cfg_chapa_opt && cfg_chapa_opt->panyo_id != 0) {
        const auto* ch = buscar_chapa_colaborante(cfg_chapa_opt->referencia_chapa);
        add_rib_lines_on_panyo(cfg_chapa_opt->panyo_id, ch->intereje_nervios_mm * 1.0e-3 * 3.0);
    }
    if (cfg_joist_opt && cfg_joist_opt->panyo_id != 0) {
        add_rib_lines_on_panyo(cfg_joist_opt->panyo_id, cfg_joist_opt->intereje_viguetas_m);
    }
    if (cfg_viga_opt && cfg_viga_opt->barra_id != 0) {
        const auto* b = obra.find_barra(cfg_viga_opt->barra_id);
        if (b) {
            const auto* n1 = obra.find_nudo(b->nudo_inicial_id);
            const auto* n2 = obra.find_nudo(b->nudo_final_id);
            if (n1 && n2) {
                const auto* perno = buscar_perno_nelson(cfg_viga_opt->referencia_perno);
                const double h_m = perno->altura_total_hsc_mm * 1.0e-3;
                const double L = (n2->pos - n1->pos).norm();
                const double step = std::max(0.10, cfg_viga_opt->separacion_longitudinal_pernos_mm * 1.0e-3);
                const int n_steps = std::max(2, static_cast<int>(L / step));
                for (int i = 1; i < n_steps; ++i) {
                    const double t = static_cast<double>(i) / static_cast<double>(n_steps);
                    const core::Vec3d p_base = n1->pos + (n2->pos - n1->pos) * t;
                    geo.segmentos_pernos_nelson.push_back({p_base, p_base + core::Vec3d{0.0, 0.0, h_m}});
                }
            }
        }
    }
    return geo;
}

std::string CompositeSlabsJoistsBeamsEngine::generar_listado_justificativo(
    const ConfiguracionForjadoChapaColaborante& cfg_chapa,
    const ResultadoForjadoChapaColaborante& res_chapa,
    const ConfiguracionForjadoViguetasJoist& cfg_joist,
    const ResultadoForjadoViguetasJoist& res_joist,
    const ConfiguracionVigaMixtaConectores& cfg_viga,
    const ResultadoVigaMixtaConectores& res_viga
) {
    std::ostringstream os;
    os << std::fixed << std::setprecision(2);
    os << "================================================================================\n";
    os << "JUSTIFICACION NORMATIVA DE FORJADOS COLABORANTES, STEEL JOISTS Y VIGAS MIXTAS\n";
    os << "Normativa activa: " << nombre_norma(cfg_viga.norma) << "\n";
    os << "================================================================================\n\n";

    os << "1. FORJADO DE CHAPA COLABORANTE (forchapa.dll — " << cfg_chapa.referencia_chapa << ")\n";
    os << "   - Canto total h_t = " << res_chapa.canto_total_ht_mm << " mm (h_c = "
       << cfg_chapa.espesor_capa_compresion_hc_mm << " mm) | Peso propio = "
       << res_chapa.peso_propio_total_kn_m2 << " kN/m^2\n";
    os << "   - Fase ejecucion  : M_Ed = " << res_chapa.momento_ed_ejecucion_knm_m
       << " / M_Rd,p = " << res_chapa.momento_rd_chapa_knm_m << " kNm/m | flecha = "
       << res_chapa.flecha_ejecucion_mm << " mm (Sopandas rec.: " << res_chapa.sopandas_minimas_recomendadas << ")\n";
    os << "   - Fase mixta ELU  : M_Ed+ = " << res_chapa.momento_ed_positivo_knm_m
       << " / M_Rd+ = " << res_chapa.momento_rd_positivo_knm_m << " kNm/m | V_Ed = "
       << res_chapa.cortante_ed_kn_m << " / V_l,Rd = " << res_chapa.rasante_longitudinal_vl_rd_kn_m << " kN/m\n";
    os << "   - Estado global   : " << res_chapa.resumen_estado << "\n\n";

    os << "2. FORJADO DE VIGUETAS METALICAS / STEEL JOISTS SJI (viguejst.dll — " << cfg_joist.referencia_vigueta << ")\n";
    os << "   - Intereje = " << cfg_joist.intereje_viguetas_m << " m | Luz = " << cfg_joist.luz_vano_m
       << " m | Peso total = " << res_joist.peso_propio_total_kn_m2 << " kN/m^2\n";
    os << "   - Solicitaciones  : M_Ed = " << res_joist.momento_ed_por_vigueta_knm << " / "
       << res_joist.momento_rd_vigueta_knm << " kNm | V_Ed = " << res_joist.cortante_ed_por_vigueta_kn
       << " / " << res_joist.cortante_rd_vigueta_kn << " kN | flecha_Q = " << res_joist.flecha_sobrecarga_mm << " mm\n";
    os << "   - Estado global   : " << res_joist.resumen_estado << "\n\n";

    os << "3. VIGA MIXTA ACERO-HORMIGON CON PERNOS CONECTORES NELSON (vgmixta.dll — " << cfg_viga.perfil_metalico << ")\n";
    os << "   - Ancho eficaz    : b_eff+ = " << res_viga.beff_positivos_mm << " mm | b_eff- = "
       << res_viga.beff_negativos_mm << " mm | I_mixta = " << res_viga.inercia_mixta_homogeneizada_cm4 << " cm^4\n";
    os << "   - Conectores      : " << res_viga.num_pernos_dispuestos_total << " x " << cfg_viga.referencia_perno
       << " | k_t = " << res_viga.factor_reductor_chapa_kt << " | P_Rd = " << res_viga.resistencia_un_perno_prd_kn
       << " kN | eta = " << res_viga.grado_conexion_eta << " (min " << res_viga.grado_conexion_minimo_eta_min << ")\n";
    os << "   - Flexion mixta   : M_Ed+ = " << cfg_viga.momento_ed_positivo_knm << " / M_Rd+ = "
       << res_viga.momento_rd_positivo_mixto_knm << " kNm | Peso pernos = " << res_viga.peso_total_pernos_kg << " kg\n";
    os << "   - Estado global   : " << res_viga.resumen_estado << "\n";
    return os.str();
}

} // namespace cypeclon::codes
