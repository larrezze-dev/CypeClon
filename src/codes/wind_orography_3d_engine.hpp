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
 * @brief Fase 23 (A-065 / P-24.2 / T-050): Normativas internacionales de acción del viento
 *        verificadas con REA en `compviento.dll`, `veviento.dll`, `vientoorog.dll`, `ec1.dll`, `frnv.dll` y `asce.dll`.
 */
enum class NormaVientoGlobal3d : std::uint8_t {
    CTE_DB_SE_AE_Espana = 0,            ///< CTE DB SE-AE (España)
    EC1_EN1991_1_4_Generico = 1,        ///< Eurocódigo 1 EN 1991-1-4 (Genérico)
    EC1_AN_Espana_Portugal_Italia = 2,  ///< EN 1991-1-4 + Anejos Nacionales España / Portugal / NTC Italia
    EC1_AN_Francia_Belgica_UK = 3,      ///< EN 1991-1-4 + Anejos Nacionales Francia / Bélgica / Reino Unido
    NV65_Francia = 4,                   ///< Règles NV65 (Francia — `frnv.dll`)
    ASCE_7_22_USA = 5,                  ///< ASCE/SEI 7-22 (y 7-05 / 7-10 / 7-16 — `asce.dll`)
    ABNT_NBR_6123_2023 = 6,             ///< ABNT NBR 6123:1988 / 2023 (Brasil / Paraguay)
    CIRSOC_102_2025 = 7,                ///< CIRSOC 102-2005 / 2025 (Argentina)
    CFE_2020_NTC_CDMX_2023 = 8,         ///< CFE Viento 2020 / NTC-CDMX 2017–2023 (México)
    NSR_10_Colombia = 9,                ///< NSR-10 Título B.6 (Colombia)
    NCh_432_Chile = 10,                 ///< NCh432 (Chile)
    IS_875_2015_India = 11              ///< IS 875 Part 3: 2015 (India — `cvtis875comp_*`)
};

/**
 * @brief Direcciones cardinales de actuación del viento (`Kzt_0`, `Kzt_90`, `Kzt_180`, `Kzt_270`,
 *        `Vxpos`, `Vypos`, `Vxneg`, `Vyneg` en `vientoorog.dll`).
 */
enum class RumboVientoCardinal : std::uint8_t {
    MasX_0deg = 0,    ///< +X (0°: viento viajando hacia +X, barlovento en x_min)
    MasY_90deg = 1,   ///< +Y (90°: viento viajando hacia +Y, barlovento en y_min)
    MenosX_180deg = 2,///< -X (180°: viento viajando hacia -X, barlovento en x_max)
    MenosY_270deg = 3 ///< -Y (270°: viento viajando hacia -Y, barlovento en y_max)
};

/**
 * @brief Tipologías topográficas / orográficas de `vientoorog.dll` (`cvtlsorogeurocod_*`, `cvtlsorogasce_*`).
 */
enum class TipoOrografiaTerreno : std::uint8_t {
    TerrenoLlano = 0,           ///< Terreno llano o pendiente Φ < 0.05 (c_o = 1.0, K_zt = 1.0)
    ColinaLoma2D = 1,           ///< Colina o loma bidimensional alargada (2D Ridge)
    ColinaConica3D = 2,         ///< Colina cónica o axilsimétrica 3D (3D Axisymmetric Hill)
    EscarpaduraAscendente = 3,  ///< Escarpadura o acantilado ascendente a barlovento (2D Escarpment)
    EscarpaduraDescendente = 4, ///< Ladera descendente a sotavento
    ValleEncajonado = 5         ///< Valle o depresión (efecto abrigo o encañonamiento)
};

enum class ModoCerramientoViento3d : std::uint8_t {
    EdificioCerrado_SinHuecos = 0,     ///< Cerrado estanco (c_pi = 0.0)
    EdificioConHuecos_MasMenosCpi = 1, ///< Huecos repartidos: genera sub-hipótesis +c_pi (+0.20) y -c_pi (-0.30)
    ParcialmenteAbierto = 2,           ///< Hueco dominante / parcialmente abierto (±0.55 ASCE 7 / +0.70/-0.50 EC1)
    MarquesinaAbierta = 3              ///< Marquesina sin cerramientos laterales (c_p,net según grado de obstrucción φ)
};

enum class TipologiaCubiertaViento : std::uint8_t {
    AutoDetectada = 0,    ///< Detección geométrica automática a partir de las normales e inclinaciones 3D
    Plana = 1,            ///< Cubierta plana (α < 5°) con o sin petos perimetrales (h_p/h)
    UnAgua = 2,           ///< Cubierta a un agua (monopitch)
    DosAguas = 3,         ///< Cubierta a dos aguas (duopitch / gable)
    CuatroAguas = 4,      ///< Cubierta a cuatro aguas (hipped roof)
    DienteDeSierra = 5,   ///< Cubierta múltiple en diente de sierra / multispan (sawtooth)
    BovedaCilindrica = 6, ///< Bóveda cilíndrica / cubierta curva facetada
    Marquesina = 7        ///< Marquesina aislada a 1 o 2 aguas
};

enum class TipoAmortiguamientoEstructural : std::uint8_t {
    AceroSoldadoAtornillado = 0, ///< δ_s = 0.05 (ζ ≈ 0.8% - 1.5%)
    HormigonArmado = 1,          ///< δ_s = 0.10 (ζ ≈ 1.6% - 2.0%)
    EstructuraMixta = 2,         ///< δ_s = 0.08
    Madera = 3                   ///< δ_s = 0.06
};

/**
 * @brief Parámetros orográficos para un rumbo concreto (`ec1topografia_datos`, `asceorografia_panel`).
 */
struct PerfilOrograficoDireccional {
    TipoOrografiaTerreno tipo{TipoOrografiaTerreno::TerrenoLlano};
    double altura_cresta_h_m{15.0};        ///< Altura del accidente topográfico H (m)
    double longitud_barlovento_lu_m{50.0}; ///< Longitud horizontal del talud a barlovento L_u / L_h (m)
    double longitud_sotavento_ld_m{60.0};  ///< Longitud horizontal del talud a sotavento L_d (m)
    double distancia_edificio_x_m{0.0};    ///< Posición x respecto a la cresta (m): <0 barlovento, 0 cresta, >0 sotavento
    double factor_canalizacion_valle{1.0}; ///< Factor de encañonamiento en valles (0.85 abrigo .. 1.15 embudo)
};

struct ResultadoOrografiaZ {
    double z_efectiva_m{0.0};
    double pendiente_phi{0.0};
    double longitud_efectiva_le_m{1.0};
    double factor_ubicacion_s{0.0};
    double co_velocidad{1.0};   ///< Factor orográfico de velocidad c_o(z) / S_1(z) / F_T / k_3(z)
    double kzt_presion{1.0};    ///< Factor topográfico sobre presión dinámica K_zt(z) / c_o^2 equivalente
};

struct PuntoPerfilPresionViento {
    double z_m{0.0};
    double ce_exposicion{1.0};
    double co_orografia{1.0};
    double kzt_topografia{1.0};
    double qp_punta_kn_m2{0.0}; ///< Presión dinámica de punta q_p(z) / q_z(z) (kN/m^2)
};

/**
 * @brief Configuración maestra del Generador Global de Viento 3D y Orografía (`veviento.dll` + `vientoorog.dll`).
 */
struct ConfiguracionVientoGlobal3d {
    NormaVientoGlobal3d norma{NormaVientoGlobal3d::CTE_DB_SE_AE_Espana};
    GradoAsperezaEntorno grado_aspereza{GradoAsperezaEntorno::GradoIII_RuralAccidentado};
    double velocidad_basica_vb_m_s{27.0};     ///< Velocidad básica v_b (EC1/CTE: 10 min; ASCE/NBR/CIRSOC: 3 s ráfaga si aplica)
    double densidad_aire_kg_m3{1.25};         ///< ρ del aire (1.25 kg/m³ EC1/CTE, 1.225 ASCE 7)
    double factor_direccional_cdir{1.0};      ///< c_dir (EC1) o K_d (ASCE 7 = 0.85..1.0)
    double factor_estacional_cseason{1.0};    ///< c_season (EC1)
    double factor_importancia_kw{1.0};        ///< S_3 (NBR 6123) / k_1 (IS 875) / K_e
    double cota_rasante_suelo_z0_m{0.0};      ///< Cota Z de rasante del terreno en el modelo 3D

    // Cerramiento, cubierta, petos y presión interior
    ModoCerramientoViento3d modo_cerramiento{ModoCerramientoViento3d::EdificioConHuecos_MasMenosCpi};
    TipologiaCubiertaViento tipologia_cubierta{TipologiaCubiertaViento::AutoDetectada};
    double cpi_presion_positiva{0.20};        ///< +c_pi (presión interior hacia fuera de las caras)
    double cpi_succion_negativa{-0.30};       ///< -c_pi (depresión interior)
    double grado_obstruccion_marquesina{0.0}; ///< φ ∈ [0.0 vacía .. 1.0 totalmente obstruida a sotavento]
    double altura_peto_cubierta_hp_m{0.0};    ///< Altura de peto perimetral h_p (m) en cubiertas planas

    // Efectos dinámicos estructurales (c_s*c_d / ráfaga G)
    bool calcular_cscd_dinamico{true};
    TipoAmortiguamientoEstructural amortiguamiento{TipoAmortiguamientoEstructural::AceroSoldadoAtornillado};
    double frecuencia_propia_hz_manual{0.0};  ///< 0 = estimación normativa automática n_1 ≈ 46 / h
    double factor_cscd_usuario{1.0};

    // Orografía direccional independiente (+X, +Y, -X, -Y)
    std::array<bool, 4> rumbos_activos{true, true, true, true};
    std::array<PerfilOrograficoDireccional, 4> orografia_por_rumbo{};

    // Opciones de generación 3D sobre el modelo
    bool aplicar_sobre_panyos{true};          ///< Genera `CargaSuperficialPanyo` (`p3dcarsup_presiones_viento`)
    bool aplicar_sobre_laminas{true};         ///< Genera `CargaLamina3d` sobre láminas exteriores MEF
    bool zonificar_bordes_esquinas{true};     ///< Subdivide paños/láminas en zonas A–C (fachadas) y F–J (cubiertas)
    bool generar_cargas_en_plantas{false};    ///< Genera `veviento_cargas_viento_en_planta` sobre `NivelPlanta`
    bool incluir_excentricidad_planta{true};  ///< `veviento_hay_excentricidad_para_carga_global_de_viento`
    double excentricidad_relativa_planta{0.05}; ///< e_acc / B (0.05 CTE/EC1, 0.15 ASCE 7)
    bool reemplazar_viento_previo_3d{true};   ///< Reemplaza limpiamente las hipótesis `[Viento3D]` anteriores
};

/**
 * @brief Zona individual generada sobre un Paño o Lámina para una hipótesis eólica concreta.
 */
struct ZonaSuperficialViento3d {
    bool es_lamina{false};          ///< false = Panyo3d, true = Lamina3d
    std::uint32_t entidad_id{0};    ///< ID del paño o lámina en `Obra`
    RumboVientoCardinal rumbo{RumboVientoCardinal::MasX_0deg};
    std::string codigo_hipotesis;   ///< p.ej. "V+X(+cpi)"
    std::string zona_normativa;     ///< "D", "E", "A", "B", "C", "F", "G", "H", "I", "J", "Marq-A/B/C"
    bool es_cubierta{false};
    std::vector<core::Vec3d> poligono_3d;
    core::Vec3d normal_exterior_unitaria{0.0, 0.0, 1.0};
    double area_zona_m2{0.0};
    double z_referencia_m{0.0};
    double qp_ze_kn_m2{0.0};
    double co_ze{1.0};
    double cscd{1.0};
    double cpe{0.0};
    double cpi{0.0};
    double presion_neta_kn_m2{0.0}; ///< Positiva = empuje hacia dentro de la superficie (-normal_exterior); Negativa = succión hacia fuera (+normal_exterior)
};

/**
 * @brief Fuerza horizontal y momento torsor por planta (`veviento_cargas_viento_en_planta`).
 */
struct CargaVientoPlanta3d {
    std::uint32_t nivel_id{0};
    std::string nombre_nivel;
    double cota_z_m{0.0};
    double altura_tributaria_m{0.0};
    double ancho_expuesto_b_m{0.0};
    RumboVientoCardinal rumbo{RumboVientoCardinal::MasX_0deg};
    std::string codigo_hipotesis;
    double qp_z_kn_m2{0.0};
    double fuerza_horizontal_kn{0.0};
    double excentricidad_m{0.0};
    double momento_torsor_mz_knm{0.0};
};

struct ResumenGeneracionViento3d {
    core::BBox3d envolvente_edificio{};
    double ancho_x_m{0.0};
    double fondo_y_m{0.0};
    double altura_coronacion_h_m{0.0};
    double presion_basica_qb_kn_m2{0.0};
    std::array<double, 4> factor_cscd_por_rumbo{1.0, 1.0, 1.0, 1.0};
    std::array<double, 4> qp_coronacion_por_rumbo_kn_m2{0.0, 0.0, 0.0, 0.0};
    std::size_t hipotesis_viento_creadas{0};
    std::size_t cargas_panyos_creadas{0};
    std::size_t cargas_laminas_creadas{0};
    std::size_t cargas_nudos_planta_creadas{0};
    std::vector<ZonaSuperficialViento3d> zonas_generadas;
    std::vector<CargaVientoPlanta3d> cargas_plantas;
};

/**
 * @brief Motor global de cálculo y zonificación 3D de Viento y Orografía (`veviento.dll`, `compviento.dll`, `vientoorog.dll`).
 */
class WindOrography3dEngine {
public:
    static std::string_view nombre_norma(NormaVientoGlobal3d norma) noexcept;
    static std::string_view nombre_rumbo(RumboVientoCardinal rumbo) noexcept;
    static std::string_view nombre_orografia(TipoOrografiaTerreno tipo) noexcept;
    static std::string_view nombre_cerramiento(ModoCerramientoViento3d modo) noexcept;
    static std::string_view nombre_tipologia_cubierta(TipologiaCubiertaViento tip) noexcept;

    static core::Vec3d vector_direccion_viento(RumboVientoCardinal rumbo) noexcept;

    /// Calcula el factor orográfico c_o(z) / K_zt(z) / S_1(z) / k_3(z) para la altura z sobre el terreno
    static ResultadoOrografiaZ calcular_factor_orografico(
        NormaVientoGlobal3d norma,
        GradoAsperezaEntorno aspereza,
        const PerfilOrograficoDireccional& perfil,
        double z_sobre_suelo_m
    ) noexcept;

    /// Calcula la presión dinámica básica q_b (kN/m²) a 10 m en terreno tipo II
    static double calcular_presion_basica_qb_kn_m2(const ConfiguracionVientoGlobal3d& cfg) noexcept;

    /// Calcula la presión dinámica de punta q_p(z) (kN/m²) incluyendo rugosidad y orografía direccional
    static PuntoPerfilPresionViento evaluar_presion_punta_z(
        const ConfiguracionVientoGlobal3d& cfg,
        RumboVientoCardinal rumbo,
        double z_global_m
    ) noexcept;

    /// Genera la curva de perfil vertical de presiones q_p(z) desde z=0 hasta z=h_max
    static std::vector<PuntoPerfilPresionViento> generar_curva_perfil_presiones(
        const ConfiguracionVientoGlobal3d& cfg,
        RumboVientoCardinal rumbo,
        double h_max_m,
        std::size_t num_puntos = 25
    );

    /// Calcula el factor estructural dinámico c_s*c_d (EC1 §6) o factor de ráfaga G (ASCE 7 §26.11)
    static double calcular_factor_dinamico_estructural(
        const ConfiguracionVientoGlobal3d& cfg,
        RumboVientoCardinal rumbo,
        double ancho_transversal_b_m,
        double fondo_paralelo_d_m,
        double altura_h_m
    ) noexcept;

    /// Recorta exactamente un polígono 3D coplanar contra el semiespacio (p - origin)·normal_plano <= offset
    static std::vector<core::Vec3d> recortar_poligono_semiespacio_3d(
        const std::vector<core::Vec3d>& poligono,
        const core::Vec3d& origen,
        const core::Vec3d& dir_unitaria,
        double limite_max,
        bool mantener_menor_igual
    );

    /// Previsualiza la zonificación 3D completa y cargas en planta sin alterar `obra`
    static ResumenGeneracionViento3d calcular_previsualizacion(
        const model::Obra& obra,
        const ConfiguracionVientoGlobal3d& cfg
    );

    /// Aplica las hipótesis incompatibles de viento, las cargas superficiales zonificadas en Paños y Láminas,
    /// las cargas por planta con excentricidad y actualiza el reparto exacto a barras en `obra`
    static ResumenGeneracionViento3d aplicar_a_obra(
        model::Obra& obra,
        const ConfiguracionVientoGlobal3d& cfg
    );

    /// Genera memoria de cálculo normativa detallada de Viento 3D y Efectos Orográficos (`veviento_listado` + `vientoorog_listado`)
    static std::string generar_listado_justificativo(
        const model::Obra& obra,
        const ConfiguracionVientoGlobal3d& cfg,
        const ResumenGeneracionViento3d& resumen
    );
};

} // namespace cypeclon::codes
