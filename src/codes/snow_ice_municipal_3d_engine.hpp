#pragma once

#include "codes/normativa_engine.hpp"
#include "codes/wind_orography_3d_engine.hpp"
#include "core/math.hpp"
#include "model/obra.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cypeclon::codes {

/**
 * @brief Fase 23 (A-066 / P-24.3 / T-051): Países y mapas climáticos zonales verificados con REA
 *        en `pobesp.dll`, `pobpor.dll`, `pobcol.dll`, `pobcan.dll`, `frnv.dll` y `bpzonmap.dll` (`stgezesp_zonas_*`).
 */
enum class PaisMapaClimatico : std::uint8_t {
    Espana = 0,     ///< `pobesp.dll` + `stgezesp_zonas_espanya` / `stgezesp_zonas_canarias`
    Portugal = 1,   ///< `pobpor.dll` + `stgezesp_zonas_portugal`
    Francia = 2,    ///< `frnv.dll` (`frnvregiontxt_*`) + `stgezesp_zonas_francia`
    EEUU = 3,       ///< `asce.dll` + `stgezesp_zonas_eeuu`
    Argentina = 4,  ///< `CIRSOC 104 / 102` + `stgezesp_zonas_argentina`
    Colombia = 5,   ///< `pobcol.dll` + `stgezesp_zonas_colombia`
    Canada = 6,     ///< `pobcan.dll` (NBCC / CSA)
    Chile = 7,      ///< `NCh431` + `stgezesp_zonas_chile`
    Mexico = 8      ///< `CFE / NTC` + `stgezesp_zonas_mexico`
};

/**
 * @brief Normativas internacionales de sobrecarga de nieve, redistribución/ventisqueros, hielo y lluvia
 *        verificadas con REA en `ctesebas.dll` (`ctedefcarganv_*`, `ctnieve_*`), `ec1.dll`, `frnv.dll` y `asce.dll`.
 */
enum class NormaNieveGlobal3d : std::uint8_t {
    CTE_DB_SE_AE_Espana = 0,        ///< CTE DB SE-AE Anejo E (Zonas 1–7, `ctnieve_*`, `ctedefcarganv_*`)
    EC1_EN1991_1_3_Europa = 1,      ///< Eurocódigo 1 EN 1991-1-3 + Anexo C (Regiones Climáticas Europeas)
    EC1_AN_Portugal_RSA = 2,        ///< EN 1991-1-3 AN Portugal (Zonas Z1, Z2, Z3 — `pobpor.dll`)
    NV65_N84_Francia = 3,           ///< Règles N84 / EN 1991-1-3 AN Francia (Regiones A1–E — `frnv.dll`)
    ASCE_7_22_USA = 4,              ///< ASCE/SEI 7-22 Cap. 7, 8 y 10 (`asce_carga_nieve_*`, lluvia sobre nieve, hielo)
    CIRSOC_104_Argentina = 5,       ///< CIRSOC 104 (Argentina)
    NBCC_CSA_Canada = 6,            ///< NBCC / CSA S16 (Canadá — `pobcan.dll`: S = I_s [S_s(C_b C_w C_s C_a) + S_r])
    NCh_431_Chile = 7               ///< NCh431 (Chile — altitud y latitud andina)
};

/**
 * @brief Exposición al viento del emplazamiento frente a nieve (`EN 1991-1-3 Tabla 5.1` / `asce_factor_exposicion_nieve_Ce`).
 */
enum class ExposicionNieveTejado : std::uint8_t {
    BarridaPorViento = 0, ///< C_e = 0.8 (EC1/CTE) o 0.85..0.90 (ASCE 7 Terreno expuesto)
    Normal = 1,           ///< C_e = 1.0 (EC1/CTE/ASCE)
    Resguardada = 2       ///< C_e = 1.2 (EC1/CTE/ASCE — hondonadas, rodeada de árboles o edificios más altos)
};

/**
 * @brief Condición térmica de la cubierta (`EN 1991-1-3 §5.2(8)` / `asce_factor_termico_Ct`).
 */
enum class CondicionTermicaCubierta : std::uint8_t {
    AisladaCalefactadaNormal = 0, ///< C_t = 1.00
    NoCalefactadaFria = 1,        ///< C_t = 1.10 (ASCE 7) / 1.00 (EC1)
    CongeladorInvernaderoFrio = 2,///< C_t = 1.20 (ASCE 7 cámaras frigoríficas)
    AcristaladaConFuerteFusion = 3///< C_t = 0.85 (alta transmitancia U > 1 W/m²K verificada)
};

/**
 * @brief Registro climático y geográfico municipal (`pobesp.dll`, `pobpor.dll`, `pobcol.dll`, `pobcan.dll`, `bpzonmap.dll`).
 */
struct RegistroTerminoMunicipal {
    PaisMapaClimatico pais{PaisMapaClimatico::Espana};
    std::string comunidad_o_region;
    std::string provincia_o_departamento;
    std::string municipio;
    bool es_capital_provincia{false};          ///< `pbe_selec_es_termino_municipal_capital_provincia`
    double altitud_m{650.0};                   ///< `pbe_estmeteo_altura_sobre_el_nivel_del_mar`
    std::uint8_t zona_climatica_nieve{1};      ///< 1..7 (CTE Anejo E / EC1 / N84 / ASCE) (`pbe_datos_texto_zona_climatica_invierno`)
    std::string codigo_zona_nieve;             ///< p.ej. "Zona 1", "Zona 2", "A2", "Z2", "pg=1.44"
    std::string codigo_zona_eolica;            ///< "A", "B", "C", "II", "Exp C"
    double velocidad_viento_vb_m_s{26.0};      ///< `pbe_estmeteo_velocidad_viento_segun_localidad`
    double carga_nieve_referencia_kn_m2{0.60}; ///< s_k,0 o p_g de referencia municipal (kN/m²)
    double aceleracion_sismica_ab_g{0.04};     ///< a_b / g o S_DS / 2.5 para autocompletado sísmico
    double intensidad_pluviometrica_mm_h{90.0};///< `pbe_pluv_intensidad_pluviometrica_mm_h` (isoyeta periodo retorno 100 años)
    double espesor_hielo_base_t0_mm{0.0};      ///< Espesor radial nominal de hielo atmosférico t_0 (mm, ASCE 7 Cap. 10 / ISO 12494)
};

/**
 * @brief Configuración maestra del Generador Global de Cargas de Nieve, Ventisqueros, Hielo, Lluvia y Municipio (`A-066`).
 */
struct ConfiguracionNieveHieloGlobal3d {
    // 1. Emplazamiento geográfico y normativa
    PaisMapaClimatico pais{PaisMapaClimatico::Espana};
    std::string provincia_seleccionada{"Madrid"};
    std::string municipio_seleccionado{"Madrid"};
    NormaNieveGlobal3d norma{NormaNieveGlobal3d::CTE_DB_SE_AE_Espana};

    std::uint8_t zona_climatica_nieve{1};      ///< Zona 1..7 (CTE Anejo E / Región climática)
    double altitud_emplazamiento_m{655.0};     ///< Altitud sobre el nivel del mar (m)
    bool usar_sk_usuario_manual{false};        ///< Si true, usa `sk_manual_kn_m2` en vez de la fórmula zonal por altitud
    double sk_manual_kn_m2{1.00};

    ExposicionNieveTejado exposicion{ExposicionNieveTejado::Normal};
    CondicionTermicaCubierta condicion_termica{CondicionTermicaCubierta::AisladaCalefactadaNormal};
    double factor_importancia_is{1.00};        ///< I_s (ASCE 7 / NBCC: 0.80, 1.00, 1.10, 1.20)
    double peso_especifico_nieve_kn_m3{2.00};  ///< γ de la nieve para ventisqueros (2.0 kN/m³ EN 1991-1-3 §5.3.6; 3.0 en aleros)
    bool impedimento_deslizamiento_faldones{false}; ///< Barreras retienenieve (`ctnieve_coef_forma_deslizamiento_impedido`)

    // 2. Acumulaciones locales / Ventisqueros 3D (`ctedefcarganv_*`, `EN 1991-1-3`, `ASCE 7 §7.7-7.8`)
    bool generar_estado_uniforme{true};              ///< Hipótesis `N_Unif` (sin redistribución por viento)
    bool generar_redistribucion_asimetrica{true};    ///< Hipótesis `N_Asim` (0.5·μ1 barlovento / 1.0·μ1 sotavento en 2 aguas)
    bool generar_acumulacion_limahoyas{true};        ///< Ventisqueros en limahoyas / encuentros interiores de faldones (`μ_2`)
    bool generar_acumulacion_saltos_cubierta{true};  ///< Ventisqueros + deslizamiento en cubiertas bajas adosadas a cuerpos altos (`l_s = 2·Δh`)
    bool generar_acumulacion_petos_obstaculos{true}; ///< Ventisqueros contra petos perimetrales (`ctedefcarganv_carga_con_parapeto`)
    double altura_peto_cubierta_m{0.0};              ///< Altura h_p del peto u obstáculo sobre cubierta (m)
    bool incluir_nieve_colgante_aleros{false};       ///< Carga lineal en borde de alero `s_e = k·s²/γ` (`ctnieve_carga_lineal_voladizo`)
    double espesor_nieve_alero_d_m{0.35};

    // 3. Manguito de Hielo Atmosférico en Perfiles / Celosías 3D (`ASCE 7 Cap. 10` / `ISO 12494`)
    bool generar_hielo_atmosferico_barras{false};
    double espesor_radial_hielo_t0_mm{12.0};         ///< Espesor radial nominal de hielo a 10 m (mm)
    double peso_especifico_hielo_kn_m3{9.00};        ///< Peso específico del hielo glaseado (~9.0 kN/m³)
    double cota_rasante_suelo_z0_m{0.0};

    // 4. Sobrecarga Hidrostática de Lluvia / Embalsamiento (`CTE` / `ASCE 7 Cap. 8`)
    bool generar_sobrecarga_lluvia{false};
    double intensidad_pluviometrica_mm_h{90.0};      ///< `pbe_pluv_intensidad_pluviometrica_mm_h`
    double altura_imbornal_emergencia_ds_mm{40.0};   ///< Cota estática hasta rebosadero secundario d_s (mm)

    // 5. Destinos de aplicación 3D y sincronización global
    bool aplicar_sobre_panyos{true};
    bool aplicar_sobre_laminas{true};
    bool sincronizar_viento_y_sismo_obra{true};      ///< Al seleccionar municipio autocompleta también Viento 3D y `DatosGeneralesObra` (sismo)
    bool reemplazar_nieve_hielo_previo_3d{true};     ///< Limpia e idempotentemente sustituye `[Nieve3D]`
};

/**
 * @brief Zona superficial de nieve o lluvia generada sobre un Paño (`Panyo3d`) o Lámina (`Lamina3d`).
 */
struct ZonaSuperficialNieveLluvia3d {
    bool es_lamina{false};
    std::uint32_t entidad_id{0};
    std::string codigo_hipotesis;       ///< "N_Unif", "N_Asim+X", "N_Asim-X", "N_Ventisq", "Q_Lluvia"
    std::string tipo_zona;              ///< "Uniforme", "Asim-Barlov", "Asim-Sotav", "Limahoya", "Salto-Cota", "Peto", "Lluvia"
    std::vector<core::Vec3d> poligono_3d;
    double area_planta_m2{0.0};
    double pendiente_alpha_deg{0.0};
    double mu_inicio{0.80};
    double mu_fin{0.80};
    double q_proy_inicio_kn_m2{0.0};    ///< Carga en proyección horizontal al inicio (o uniforme si !es_trapecial)
    double q_proy_fin_kn_m2{0.0};       ///< Carga en proyección horizontal al final del ventisquero
    bool es_trapecial_variable{false};  ///< true en ventisqueros de salto de cota, peto o limahoya
    core::Vec3d punto_origen_ley{0.0, 0.0, 0.0};
    core::Vec3d dir_avance_ley{1.0, 0.0, 0.0};
    double longitud_ventisquero_ls_m{0.0};
};

/**
 * @brief Carga lineal generada en barra 3D por manguito de hielo atmosférico o nieve colgante en alero.
 */
struct CargaLinealHieloAlero3d {
    std::uint32_t barra_id{0};
    std::string codigo_hipotesis;       ///< "H_Hielo" o "N_Unif" (alero)
    std::string concepto;               ///< "Manguito de hielo radial" o "Nieve colgante en voladizo/alero"
    double espesor_hielo_td_mm{0.0};
    double diametro_envolvente_dc_mm{0.0};
    double ancho_expuesto_incrementado_mm{0.0};
    double q_vertical_kn_m{0.0};        ///< Peso lineal gravitatorio hacia -Z (kN/m)
};

struct ResumenGeneracionNieveHielo3d {
    double sk_terreno_kn_m2{0.0};       ///< Carga característica de nieve sobre terreno horizontal s_k / p_g (kN/m²)
    double ce_exposicion{1.0};
    double ct_termico{1.0};
    double sobrecarga_lluvia_sobre_nieve_kn_m2{0.0}; ///< Sobrecarga adicional rain-on-snow (ASCE 7 §7.10 / NBCC S_r)
    double q_lluvia_embalsamiento_kn_m2{0.0};        ///< R = 0.0098*(d_s + d_h) (kN/m²)
    std::size_t limahoyas_detectadas{0};
    std::size_t saltos_cubierta_detectados{0};
    std::size_t hipotesis_creadas{0};
    std::size_t cargas_panyos_creadas{0};
    std::size_t cargas_laminas_creadas{0};
    std::size_t cargas_lineales_hielo_alero_creadas{0};
    std::vector<ZonaSuperficialNieveLluvia3d> zonas_superficiales;
    std::vector<CargaLinealHieloAlero3d> cargas_lineales;
};

/**
 * @brief Motor global de Base Geográfica Municipal (`pobesp.dll`, `bpzonmap.dll`) y Generador 3D de Cargas de Nieve,
 *        Ventisqueros, Manguito de Hielo y Lluvia (`ec1.dll`, `ctesebas.dll`, `frnv.dll`, `asce.dll`).
 */
class SnowIceMunicipal3dEngine {
public:
    static std::string_view nombre_pais(PaisMapaClimatico pais) noexcept;
    static std::string_view nombre_norma(NormaNieveGlobal3d norma) noexcept;
    static std::string_view nombre_exposicion(ExposicionNieveTejado exp) noexcept;
    static std::string_view nombre_condicion_termica(CondicionTermicaCubierta ct) noexcept;

    // --- 1. Base Geográfica y Climática Municipal (`pobesp.dll`, `pobpor.dll`, `pobcol.dll`, `pobcan.dll`, `bpzonmap.dll`) ---
    static const std::vector<RegistroTerminoMunicipal>& catalogo_municipios();
    static std::vector<std::string> listar_provincias(PaisMapaClimatico pais);
    static std::vector<RegistroTerminoMunicipal> listar_municipios_provincia(
        PaisMapaClimatico pais,
        std::string_view provincia
    );
    static std::optional<RegistroTerminoMunicipal> buscar_municipio(
        PaisMapaClimatico pais,
        std::string_view nombre_municipio
    );
    static bool aplicar_municipio_a_configuracion(
        const RegistroTerminoMunicipal& mun,
        ConfiguracionNieveHieloGlobal3d& cfg_nieve,
        ConfiguracionVientoGlobal3d* cfg_viento_opt = nullptr,
        model::Obra* obra_opt = nullptr
    );

    // --- 2. Cálculos Normativos de Nieve sobre Terreno, Coeficientes de Forma, Hielo y Lluvia ---
    static double calcular_sk_terreno_kn_m2(const ConfiguracionNieveHieloGlobal3d& cfg) noexcept;
    static double obtener_ce_exposicion(NormaNieveGlobal3d norma, ExposicionNieveTejado exp) noexcept;
    static double obtener_ct_termico(NormaNieveGlobal3d norma, CondicionTermicaCubierta ct) noexcept;

    /// Coeficiente de forma μ_1(α) o C_s(α) para faldón aislado (`EN 1991-1-3 Tabla 5.2` / `ctnieve_*` / `asce_coeficiente_pendiente_Cs_*`)
    static double calcular_coeficiente_forma_mu1(
        const ConfiguracionNieveHieloGlobal3d& cfg,
        double angulo_faldon_deg
    ) noexcept;

    /// Coeficiente de acumulación en limahoya / encuentro de dos faldones μ_2(ᾱ) (`EN 1991-1-3 Tabla 5.2` / `ctedefcarganv_*`)
    static double calcular_coeficiente_limahoya_mu2(double angulo_medio_deg) noexcept;

    /// Espesor radial de hielo escalado con la altura t_d(z) (mm) y carga lineal gravitatoria (kN/m) (`ASCE 7-22 Cap. 10` / `ISO 12494`)
    static CargaLinealHieloAlero3d evaluar_manguito_hielo_barra(
        const ConfiguracionNieveHieloGlobal3d& cfg,
        const model::Barra3d& barra,
        double z_media_barra_m
    );

    /// Sobrecarga hidrostática de lluvia y embalsamiento R = 0.0098 * (d_s + d_h) (kN/m²) (`ASCE 7-22 Cap. 8` / `CTE`)
    static double calcular_sobrecarga_lluvia_kn_m2(const ConfiguracionNieveHieloGlobal3d& cfg) noexcept;

    // --- 3. Detección Geométrica 3D, Previsualización y Aplicación sobre `model::Obra` ---
    static ResumenGeneracionNieveHielo3d calcular_previsualizacion(
        const model::Obra& obra,
        const ConfiguracionNieveHieloGlobal3d& cfg
    );

    static ResumenGeneracionNieveHielo3d aplicar_a_obra(
        model::Obra& obra,
        const ConfiguracionNieveHieloGlobal3d& cfg
    );

    static std::string generar_listado_justificativo(
        const model::Obra& obra,
        const ConfiguracionNieveHieloGlobal3d& cfg,
        const ResumenGeneracionNieveHielo3d& resumen
    );
};

} // namespace cypeclon::codes
