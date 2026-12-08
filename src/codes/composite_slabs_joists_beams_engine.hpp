#pragma once

#include "codes/normativa_engine.hpp"
#include "core/math.hpp"
#include "model/obra.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace cypeclon::codes {

/**
 * @brief Fase 24 (A-067 / P-25.1 / T-052): Normativa de cálculo mixto acero-hormigón y viguetas metálicas
 *        verificada con REA en `forchapa.dll` (82 exports), `viguejst.dll` (42 exports) y `vgmixta.dll` (54 exports).
 */
enum class NormaElementosMixtos : std::uint8_t {
    Eurocodigo4_EN1994_1_1 = 0, ///< Eurocódigo 4 EN 1994-1-1 / Código Estructural (España / Europa)
    ANSI_AISC_360_22_SDI_SJI = 1///< ANSI/AISC 360-22 Cap. I + ANSI/SDI C-2017 + SJI 100 (EE.UU. / Internacional)
};

// ============================================================================
// 1. FORJADOS DE CHAPA COLABORANTE (`forchapa.dll` — `frcbib_*`, `frcarm_*`, `frcpanyo_*`)
// ============================================================================

struct ChapaGrecadaCatalogoSpec {
    std::string serie_fabricante;       ///< "Europerfil", "ArcelorMittal", "Kingspan ComFlor", "Hiansa", "Vulcraft"
    std::string referencia_perfil;      ///< "Haircol 59S (e=0.80)", "Cofraplus 60 (e=0.88)", "ComFlor 80 (e=1.00)", etc.
    double altura_greca_hp_mm{60.0};    ///< Altura de greca h_p (mm)
    double intereje_nervios_mm{200.0};  ///< Paso entre nervios (`frcpanyo_intereje`) (mm)
    double ancho_medio_nervio_b0_mm{100.0}; ///< Ancho medio de nervio relleno b_0 (`frcpanyo_ancho_nervio_para_esfuerzos`) (mm)
    double ancho_panel_util_mm{1000.0}; ///< Ancho útil comercial de bandeja (`frcpanyo_ancho_panel`) (mm)
    double espesor_chapa_mm{0.80};      ///< Espesor nominal de acero t (`frcpanyo_espesor_chapa`) (mm)
    double fy_chapa_mpa{320.0};         ///< Límite elástico S280GD / S320GD / S350GD (MPa)
    double area_eficaz_chapa_cm2_m{10.8};///< Área eficaz A_pe por metro de ancho (cm²/m)
    double inercia_chapa_cm4_m{58.0};   ///< Inercia eficaz de la chapa sola I_p en fase de ejecución (cm⁴/m)
    double w_elastico_chapa_cm3_m{16.5};///< Módulo resistente elástico W_el,p en ejecución (cm³/m)
    double peso_chapa_kn_m2{0.105};     ///< Peso propio de la chapa (`frcpanyo_peso_total_de_la_chapa`) (kN/m²)
    double coef_rasante_m_n_mm2{185.0}; ///< Coeficiente empírico m de rasante longitudinal EN 1994-1-1 §9.7.3
    double coef_rasante_k_n_mm2{0.12};  ///< Coeficiente empírico k de rasante longitudinal EN 1994-1-1 §9.7.3
};

struct ConfiguracionForjadoChapaColaborante {
    std::uint32_t panyo_id{0};                  ///< ID del `Panyo3d` asociado en `Obra`
    NormaElementosMixtos norma{NormaElementosMixtos::Eurocodigo4_EN1994_1_1};
    std::string referencia_chapa{"Cofraplus 60 (e=0.88)"};
    bool con_accion_colaborante{true};          ///< `frcpanyo_con_encofrado_colaborante` (true = colaborante, false = encofrado perdido)
    bool extremos_anclados_con_pernos{true};    ///< `frcpanyo_ext_anclados_*` vs `frcpanyo_ext_libres_*`
    double espesor_capa_compresion_hc_mm{60.0}; ///< Capa de hormigón sobre cresta de greca h_c >= 50 mm (`frcpanyo_espesor_capa_compresion`)
    std::string hormigon_losa{"C25/30"};
    double luz_calculo_nervio_m{3.20};          ///< Luz libre entre vigas secundarias (m) (si 0, se deduce automáticamente del `Panyo3d`)
    std::uint32_t num_vanos_continuos{2};       ///< 1 = biapoyado, >=2 = continuo
    std::uint32_t filas_sopandas_usuario{0};    ///< 0 = sin sopandas; >0 = sopandado en ejecución

    // Armadura pasiva adicional en nervios (positivos) y mallazo/negativos (`frcarm_*`)
    bool disponer_armadura_positivos{false};    ///< `frcpanyo_asigna_armadura_positivos`
    double diametro_barra_nervio_pos_mm{10.0};
    double diametro_negativos_mm{10.0};
    double separacion_negativos_cm{15.0};
    double cargas_muertas_adicionales_kn_m2{1.50}; ///< Solado + tabiquería + instalaciones
    double sobrecarga_uso_kn_m2{3.00};
};

struct ResultadoForjadoChapaColaborante {
    double canto_total_ht_mm{120.0};            ///< `frcpanyo_canto_total` = h_p + h_c
    double volumen_hormigon_m3_m2{0.090};       ///< `frcpanyo_volumen_hormigon_por_m2`
    double peso_propio_total_kn_m2{2.35};       ///< `frcpanyo_peso_superficial` (chapa + hormigón)

    // Fase 1: Ejecución / Hormigonado (`frcpanyo_flecha_en_ejecucion`, `frcpanyo_necesita_sopandas`)
    double momento_ed_ejecucion_knm_m{0.0};
    double momento_rd_chapa_knm_m{0.0};
    double flecha_ejecucion_mm{0.0};
    double flecha_limite_ejecucion_mm{16.0};
    bool necesita_sopandas{false};              ///< `frcpanyo_necesita_sopandas`
    std::uint32_t sopandas_minimas_recomendadas{0};

    // Fase 2: Estado Mixto Definitivo ELU + ELS (`EN 1994-1-1 §9.7` / `SDI C-2017`)
    double momento_ed_positivo_knm_m{0.0};
    double momento_rd_positivo_knm_m{0.0};
    double momento_ed_negativo_knm_m{0.0};
    double momento_rd_negativo_knm_m{0.0};
    double cortante_ed_kn_m{0.0};
    double rasante_longitudinal_vl_rd_kn_m{0.0};
    double cortante_vertical_vv_rd_kn_m{0.0};
    double flecha_activa_servicio_mm{0.0};
    double flecha_limite_servicio_mm{12.8};

    // Propiedades equivalentes para el solver 3D (`frcpanyo_inercia_y_por_metro_front_*`)
    double inercia_homogeneizada_cm4_m{0.0};
    double inercia_torsion_j_cm4_m{0.0};
    double area_cortante_z_cm2_m{0.0};

    double aprovechamiento_maximo{0.0};
    bool cumple_espesor_minimo{true};
    bool cumple_global{true};
    std::string resumen_estado;
};

// ============================================================================
// 2. FORJADOS DE VIGUETAS METÁLICAS Y CELOSÍAS *STEEL JOISTS* SJI (`viguejst.dll`)
// ============================================================================

struct ViguetaJoistCatalogoSpec {
    std::string serie;                  ///< "SJI K-Series", "SJI LH-Series", "Vigueta IPE", "Vigueta Conformada CF"
    std::string referencia;             ///< "12K3", "16K5", "20K7", "24K9", "28LH06", "IPE 160", "CF-200x2.5"
    bool es_celosia_joist_sji{true};    ///< true = Open-Web Steel Joist, false = vigueta alma llena laminada/conformada
    bool es_conformada{false};          ///< `vgjfor_tiene_perfil_metalico_conformado`
    double canto_vigueta_mm{305.0};
    double ancho_ala_cordon_mm{76.0};   ///< `vgjvta_ancho`
    double peso_lineal_kg_m{8.5};       ///< `vgjvta_peso_lineal_*`
    double inercia_x_cm4{2350.0};       ///< `vgjvta_inercia_eje_horizontal`
    double inercia_torsion_j_cm4{12.0}; ///< `vgjvta_inercia_torsion`
    double area_cortante_vz_cm2{6.5};   ///< `vgjvta_area_corte_vertical`
    double momento_ultimo_rd_knm{26.5}; ///< Capacidad última a flexión M_Rd / φM_n
    double cortante_ultimo_rd_kn{32.0}; ///< Capacidad última a cortante en apoyo V_Rd / φV_n
};

struct ConfiguracionForjadoViguetasJoist {
    std::uint32_t panyo_id{0};
    NormaElementosMixtos norma{NormaElementosMixtos::ANSI_AISC_360_22_SDI_SJI};
    std::string referencia_vigueta{"16K5"};
    double intereje_viguetas_m{0.80};           ///< `vgjfor_intereje` (m)
    double espesor_losa_superior_hc_mm{65.0};   ///< `vgjfor_espesor_capa_compresion` (mm)
    double luz_vano_m{7.20};
    double cargas_muertas_adicionales_kn_m2{1.20};
    double sobrecarga_uso_kn_m2{2.50};
};

struct ResultadoForjadoViguetasJoist {
    double canto_total_mm{0.0};                 ///< `vgjfor_canto_total`
    double peso_propio_total_kn_m2{0.0};        ///< `vgjfor_peso_propio_losa` + viguetas/intereje
    double volumen_hormigon_m3_m2{0.0};         ///< `vgjfor_volumen_superficial_hormigon`
    std::uint32_t num_viguetas_en_panyo{0};
    double momento_ed_por_vigueta_knm{0.0};
    double momento_rd_vigueta_knm{0.0};
    double cortante_ed_por_vigueta_kn{0.0};
    double cortante_rd_vigueta_kn{0.0};
    double flecha_sobrecarga_mm{0.0};           ///< `vgjvta_calcular_datos_flecha` (<= L/360)
    double flecha_total_mm{0.0};                ///< <= L/240
    double aprovechamiento_maximo{0.0};
    bool cumple_global{true};
    std::string perfil_optimo_sugerido;
    std::string resumen_estado;
};

// ============================================================================
// 3. VIGAS MIXTAS ACERO-HORMIGÓN CON PERNOS CONECTORES NELSON (`vgmixta.dll`)
// ============================================================================

struct PernoConectorNelsonSpec {
    std::string referencia;             ///< "Ø19x100 (ISO 13918)", "Ø19x125", "Ø22x125", etc. (`vgmperno_pernos_predefinidos`)
    double diametro_vastago_d_mm{19.0};
    double altura_total_hsc_mm{100.0};
    double fu_mpa{450.0};               ///< Resistencia última a tracción del acero del perno (450–500 MPa)
    double peso_unitario_kg{0.26};      ///< Para `vgmixta_peso_de_pernos_kg`
};

enum class OrientacionChapaSobreViga : std::uint8_t {
    LosaMacizaSinChapa = 0,          ///< k_t = k_l = 1.00
    GrecasPerpendicularesAViga = 1,  ///< Factor reductor k_t (EN 1994-1-1 §6.6.4.2) / R_g·R_p (AISC 360 §I8.2a)
    GrecasParalelasAViga = 2         ///< Factor reductor k_l (EN 1994-1-1 §6.6.4.1)
};

struct ConfiguracionVigaMixtaConectores {
    std::uint32_t barra_id{0};                  ///< ID de la `Barra3d` metálica en `Obra`
    NormaElementosMixtos norma{NormaElementosMixtos::Eurocodigo4_EN1994_1_1};
    std::string perfil_metalico{"IPE 300"};
    std::string acero_perfil{"S275"};
    std::string hormigon_losa{"C25/30"};
    double longitud_viga_m{8.00};
    double separacion_izq_m{2.50};              ///< Distancia libre a la viga paralela izquierda
    double separacion_der_m{2.50};              ///< Distancia libre a la viga paralela derecha
    bool es_viga_borde_un_lado{false};          ///< Si true, solo tiene ala colaborante en un lado
    double canto_total_losa_ht_mm{120.0};       ///< Canto total de la losa h_t = h_p + h_c (mm)
    double altura_greca_chapa_hp_mm{60.0};      ///< 0 si losa maciza
    double ancho_medio_nervio_b0_mm{100.0};
    OrientacionChapaSobreViga orientacion_chapa{OrientacionChapaSobreViga::GrecasPerpendicularesAViga};

    // Conectores perno Nelson (`vgmixta_panel_pernos`)
    std::string referencia_perno{"Ø19x100 (ISO 13918)"};
    std::uint32_t pernos_por_nervio_o_fila{1};  ///< n_r = 1 o 2 pernos por onda/fila
    double separacion_longitudinal_pernos_mm{200.0};
    double area_armadura_negativos_cm2{10.05};  ///< Armadura longitudinal dentro de b_eff en apoyos (p.ej. 8Ø12 = 9.05 cm²)

    // Solicitaciones de diseño (si 0, se calculan automáticamente a partir de cargas tributarias o del solver)
    double momento_ed_positivo_knm{185.0};
    double momento_ed_negativo_knm{0.0};
    double cortante_ed_kn{115.0};
    double carga_servicio_els_kn_m{14.0};
};

struct ResultadoVigaMixtaConectores {
    double beff_positivos_mm{0.0};              ///< `vgmixta_anchos_efectivos_de_positivos_a_cada_lado_perfil`
    double beff_negativos_mm{0.0};              ///< `vgmixta_ancho_efectivo_apoyo_ubicacion_negativos`
    double coord_z_cdg_elastico_mm{0.0};        ///< `vgmixta_coord_z_cdg` desde fibra inferior del acero
    double inercia_mixta_homogeneizada_cm4{0.0};///< `vgmixta_ancho_efectivo_para_inercia_front`

    // Conectores y grado de conexión η = N / N_f (`EN 1994-1-1 §6.6` / `AISC 360 §I8`)
    double factor_reductor_chapa_kt{1.0};
    double resistencia_un_perno_prd_kn{0.0};
    double rasante_necesario_positivos_vl_kn{0.0}; ///< `vgmixta_rasante_pernos_zona_positivos`
    double rasante_necesario_negativos_vl_kn{0.0}; ///< `vgmixta_rasante_pernos_zona_negativos`
    std::uint32_t num_pernos_dispuestos_total{0};  ///< `vgmixta_numero_de_conectores`
    std::uint32_t num_pernos_conexion_completa{0};
    double grado_conexion_eta{1.0};
    double grado_conexion_minimo_eta_min{0.40};
    double peso_total_pernos_kg{0.0};              ///< `vgmixta_peso_de_pernos_kg`

    // Capacidades resistentes ELU y flecha ELS
    double momento_rd_positivo_mixto_knm{0.0};
    double momento_rd_negativo_mixto_knm{0.0};     ///< `vgmixta_momento_ultimo_negativo`
    double cortante_plastico_alma_vrd_kn{0.0};
    double flecha_servicio_mixta_mm{0.0};
    double flecha_limite_mm{0.0};

    double aprovechamiento_flexion{0.0};
    double aprovechamiento_pernos{0.0};
    double aprovechamiento_maximo{0.0};
    bool cumple_pernos{true};                      ///< `!vgmixta_hay_errores_de_comprobacion_de_pernos`
    bool cumple_global{true};
    std::string resumen_estado;
};

/**
 * @brief Geometría 3D generada para visualización de grecas de chapa colaborante, viguetas *Steel Joists*
 *        y pernos conectores Nelson (`frcpanyo_append_chapa_salida_3D`, `vgjvta_append_salida_3D`, `vgmixta_contorno_pernos_*`).
 */
struct Geometria3dElementosMixtos {
    std::vector<std::pair<core::Vec3d, core::Vec3d>> segmentos_grecas_y_joists;
    std::vector<std::pair<core::Vec3d, core::Vec3d>> segmentos_pernos_nelson;
};

/**
 * @brief Motor unificado de Forjados de Chapa Colaborante (`forchapa.dll`), Viguetas / *Steel Joists* (`viguejst.dll`)
 *        y Vigas Mixtas Acero-Hormigón con Pernos Conectores (`vgmixta.dll`).
 */
class CompositeSlabsJoistsBeamsEngine {
public:
    static std::string_view nombre_norma(NormaElementosMixtos norma) noexcept;

    // --- Catálogos verificados con REA ---
    static const std::vector<ChapaGrecadaCatalogoSpec>& catalogo_chapas_colaborantes();
    static const ChapaGrecadaCatalogoSpec* buscar_chapa_colaborante(std::string_view ref) noexcept;

    static const std::vector<ViguetaJoistCatalogoSpec>& catalogo_viguetas_y_joists();
    static const ViguetaJoistCatalogoSpec* buscar_vigueta_o_joist(std::string_view ref) noexcept;

    static const std::vector<PernoConectorNelsonSpec>& catalogo_pernos_nelson();
    static const PernoConectorNelsonSpec* buscar_perno_nelson(std::string_view ref) noexcept;

    // --- 1. Cálculo y Dimensionamiento de Forjado de Chapa Colaborante (`forchapa.dll`) ---
    static ResultadoForjadoChapaColaborante comprobar_forjado_chapa_colaborante(
        const ConfiguracionForjadoChapaColaborante& cfg
    );
    static void aplicar_forjado_chapa_a_panyo_obra(
        model::Obra& obra,
        const ConfiguracionForjadoChapaColaborante& cfg,
        const ResultadoForjadoChapaColaborante& res
    );

    // --- 2. Cálculo y Dimensionamiento de Forjado de Viguetas / *Steel Joists* (`viguejst.dll`) ---
    static ResultadoForjadoViguetasJoist comprobar_forjado_viguetas_joist(
        const ConfiguracionForjadoViguetasJoist& cfg,
        double ancho_transversal_panyo_m = 6.0
    );
    static void aplicar_forjado_joist_a_panyo_obra(
        model::Obra& obra,
        const ConfiguracionForjadoViguetasJoist& cfg,
        const ResultadoForjadoViguetasJoist& res
    );

    // --- 3. Cálculo y Dimensionamiento de Viga Mixta con Pernos Conectores (`vgmixta.dll`) ---
    static ResultadoVigaMixtaConectores comprobar_viga_mixta_conectores(
        const ConfiguracionVigaMixtaConectores& cfg
    );
    static ConfiguracionVigaMixtaConectores dimensionar_conectores_viga_mixta(
        const ConfiguracionVigaMixtaConectores& cfg_inicial
    );

    // --- 4. Geometría 3D extruida / alámbrica de grecas, celosías Joist y pernos Nelson ---
    static Geometria3dElementosMixtos construir_geometria_3d(
        const model::Obra& obra,
        const ConfiguracionForjadoChapaColaborante* cfg_chapa_opt,
        const ConfiguracionForjadoViguetasJoist* cfg_joist_opt,
        const ConfiguracionVigaMixtaConectores* cfg_viga_opt
    );

    // --- 5. Listado justificativo normativo completo ---
    static std::string generar_listado_justificativo(
        const ConfiguracionForjadoChapaColaborante& cfg_chapa,
        const ResultadoForjadoChapaColaborante& res_chapa,
        const ConfiguracionForjadoViguetasJoist& cfg_joist,
        const ResultadoForjadoViguetasJoist& res_joist,
        const ConfiguracionVigaMixtaConectores& cfg_viga,
        const ResultadoVigaMixtaConectores& res_viga
    );
};

} // namespace cypeclon::codes
