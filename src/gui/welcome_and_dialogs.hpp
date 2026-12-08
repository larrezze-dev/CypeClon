#pragma once

#include "cad/cad_engine.hpp"
#include "cad/results_visualization_engine.hpp"
#include "codes/composite_slabs_joists_beams_engine.hpp"
#include "codes/design_check_engine.hpp"
#include "codes/normativa_engine.hpp"
#include "codes/snow_ice_municipal_3d_engine.hpp"
#include "codes/wind_orography_3d_engine.hpp"
#include "connections/connections_engine.hpp"
#include "foundation/foundation_engine.hpp"
#include "gui/docking_system.hpp"
#include "gui/theme_palette.hpp"
#include "io/reports_drawings_bim_engine.hpp"
#include "model/obra.hpp"
#include "solver/solver_engine.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace cypeclon::gui {

struct WelcomeButtonSpec {
    std::string id;
    std::string label;
    RectPx rect;
};

struct RecentProjectEntry {
    std::size_t index{1};
    std::string display_path;
    std::string description;
    RectPx rect;
};

/**
 * @brief Modelo de la Pantalla de Bienvenida (`01_startup_welcome_screen.png`) mostrada cuando
 *        no hay obra abierta (`!ebabase_hay_obra()`).
 */
class WelcomeScreenModel {
public:
    WelcomeScreenModel();

    static constexpr std::string_view kNoWorkStatusMessage =
        "Para utilizar el programa, debe tener una obra abierta. Puede crear una obra nueva o abrir una existente.";

    RgbColor background_color() const noexcept { return RgbColor{115, 115, 115}; } // #737373

    const RectPx& columna_archivo_rect() const noexcept { return col_archivo_rect_; }
    const RectPx& columna_ultimos_ficheros_rect() const noexcept { return col_ultimos_rect_; }
    const RectPx& columna_ayuda_rect() const noexcept { return col_ayuda_rect_; }

    const std::vector<WelcomeButtonSpec>& botones_archivo() const noexcept { return botones_archivo_; }
    const std::vector<RecentProjectEntry>& ultimos_ficheros() const noexcept { return ultimos_ficheros_; }
    const WelcomeButtonSpec& boton_mas_ficheros() const noexcept { return boton_mas_ficheros_; }
    const std::vector<std::string>& enlaces_ayuda() const noexcept { return enlaces_ayuda_; }
    const WelcomeButtonSpec& boton_gestion_licencias() const noexcept { return boton_gestion_licencias_; }

    void add_recent_file(std::string_view path, std::string_view description = "");

private:
    RectPx col_archivo_rect_{560, 402, 139, 283};
    RectPx col_ultimos_rect_{721, 402, 404, 283};
    RectPx col_ayuda_rect_{1147, 402, 213, 283};

    std::vector<WelcomeButtonSpec> botones_archivo_;
    std::vector<RecentProjectEntry> ultimos_ficheros_;
    WelcomeButtonSpec boton_mas_ficheros_{"ultimos_mas", "Más...", {902, 672, 43, 27}};
    std::vector<std::string> enlaces_ayuda_;
    WelcomeButtonSpec boton_gestion_licencias_{"ayuda_licencias", "Gestión de licencias", {1231, 716, 136, 28}};
};

/**
 * @brief Modo de creación en el asistente de Nueva Obra (`03_dialog_wizard_nueva_obra.png`, `e3dcomun`, `imporstr`, `bimcenter`, `ed3genport`).
 */
enum class ModoCreacionNuevaObra : std::uint8_t {
    ObraVacia = 0,                ///< "Obra vacía" (por defecto)
    IntroduccionAutomaticaIFC = 1,///< "Introducción automática IFC" (BIMserver.center / bimcenter.dll)
    ImportacionDxfDwgTxt = 2,     ///< Importación de ficheros DXF/DWG/TXT (imporstr.dll)
    GeneradorPorticos = 3         ///< Generador de Pórticos integrado (ed3genport)
};

struct WireframeSegment3d {
    core::Vec3d a;
    core::Vec3d b;
};

/**
 * @brief 1. Diálogo modal `Nueva obra` (`02_dialog_nueva_obra.png`, `CypeDialogo`, `696, 378, 537x285`).
 */
class DialogoNuevaObra {
public:
    DialogoNuevaObra();

    static constexpr std::string_view kWindowClass = "CypeDialogo";
    static constexpr RgbColor kTitleBarRed{168, 32, 26};

    const RectPx& dialog_rect() const noexcept { return dialog_rect_; }
    const RectPx& grupo_nombre_rect() const noexcept { return grupo_nombre_rect_; }
    const RectPx& grupo_descripcion_rect() const noexcept { return grupo_descripcion_rect_; }
    const RectPx& edit_clave_rect() const noexcept { return edit_clave_rect_; }
    const RectPx& edit_descripcion_rect() const noexcept { return edit_descripcion_rect_; }
    const RectPx& boton_examinar_rect() const noexcept { return boton_examinar_rect_; }
    const RectPx& boton_aceptar_rect() const noexcept { return boton_aceptar_rect_; }
    const RectPx& boton_cancelar_rect() const noexcept { return boton_cancelar_rect_; }

    const std::string& directorio() const noexcept { return directorio_; }
    void set_directorio(std::string dir);

    const std::string& nombre_fichero() const noexcept { return nombre_fichero_; }
    void set_nombre_fichero(std::string clave);

    const std::string& descripcion() const noexcept { return descripcion_; }
    void set_descripcion(std::string desc) { descripcion_ = std::move(desc); }

    std::filesystem::path full_ed3_path() const;
    bool requires_overwrite_confirmation() const;
    static constexpr std::string_view overwrite_prompt_message() noexcept {
        return "El fichero ya existe. ¿Desea sobreescribirlo?";
    }

    bool accept(model::Obra& obra) const;

private:
    RectPx dialog_rect_{696, 378, 537, 285};
    RectPx grupo_nombre_rect_{717, 425, 495, 105};
    RectPx boton_examinar_rect_{1125, 451, 72, 27};
    RectPx edit_clave_rect_{841, 492, 328, 23};
    RectPx grupo_descripcion_rect_{717, 538, 495, 64};
    RectPx edit_descripcion_rect_{732, 564, 465, 23};
    RectPx boton_aceptar_rect_{707, 625, 75, 27};
    RectPx boton_cancelar_rect_{1152, 625, 70, 27};

    std::string directorio_{"D:\\CYPE Ingenieros\\Proyectos\\CYPE 3D\\"};
    std::string nombre_fichero_{"Obra1"};
    std::string descripcion_{"Nave industrial metálica"};
};

/**
 * @brief 2. Asistente `Nueva obra` (`03_dialog_wizard_nueva_obra.png`, `CypeDialogo`, `624, 292, 682x457`).
 */
class AsistenteNuevaObra {
public:
    AsistenteNuevaObra();

    static constexpr std::string_view kWindowClass = "CypeDialogo";
    static constexpr RgbColor kTitleBarRed{168, 32, 26};

    const RectPx& dialog_rect() const noexcept { return dialog_rect_; }
    const RectPx& radio_obra_vacia_rect() const noexcept { return radio_obra_vacia_rect_; }
    const RectPx& radio_ifc_rect() const noexcept { return radio_ifc_rect_; }
    const RectPx& preview_canvas_rect() const noexcept { return preview_canvas_rect_; }
    const RectPx& boton_aceptar_rect() const noexcept { return boton_aceptar_rect_; }
    const RectPx& boton_cancelar_rect() const noexcept { return boton_cancelar_rect_; }

    ModoCreacionNuevaObra modo_seleccionado() const noexcept { return modo_; }
    void set_modo_seleccionado(ModoCreacionNuevaObra modo) noexcept;

    const std::string& ruta_fichero_importacion() const noexcept { return ruta_importacion_; }
    void set_ruta_fichero_importacion(std::string path) { ruta_importacion_ = std::move(path); }

    const std::string& perfil_importacion_defecto() const noexcept { return perfil_importacion_; }
    void set_perfil_importacion_defecto(std::string p) { if (!p.empty()) perfil_importacion_ = std::move(p); }

    const std::string& material_importacion_defecto() const noexcept { return material_importacion_; }
    void set_material_importacion_defecto(std::string m) { if (!m.empty()) material_importacion_ = std::move(m); }

    const std::string& proyecto_bimserver_id() const noexcept { return proyecto_bimserver_id_; }
    void set_proyecto_bimserver_id(std::string id) { proyecto_bimserver_id_ = std::move(id); }

    // Previsualización vectorial 3D en CypeAreaDibujo (629, 384, 672x320)
    const std::vector<WireframeSegment3d>& preview_wireframe_3d() const noexcept { return preview_segments_; }
    void rebuild_preview_wireframe() { build_preview_wireframe(); }

    codes::ConfiguracionGeneradorPorticos& config_generador_porticos_mut() noexcept { return cfg_porticos_; }
    const codes::ConfiguracionGeneradorPorticos& config_generador_porticos() const noexcept { return cfg_porticos_; }

    const io::ResultadoImportacionCad& ultimo_resultado_importacion() const noexcept { return ultimo_res_importacion_; }

    // Aplica la inicialización geométrica según el modo seleccionado (Vacía / IFC / DXF / Generador de Pórticos)
    bool apply_creation_mode(model::Obra& obra) const;

private:
    void build_preview_wireframe();

    RectPx dialog_rect_{624, 292, 682, 457};
    RectPx radio_obra_vacia_rect_{640, 334, 80, 16};
    RectPx radio_ifc_rect_{640, 356, 178, 16};
    RectPx preview_canvas_rect_{629, 384, 672, 320};
    RectPx boton_aceptar_rect_{635, 711, 75, 27};
    RectPx boton_cancelar_rect_{1225, 711, 70, 27};

    ModoCreacionNuevaObra modo_{ModoCreacionNuevaObra::ObraVacia};
    std::string ruta_importacion_;
    std::string perfil_importacion_{"IPE 200"};
    std::string material_importacion_{"S275"};
    std::string proyecto_bimserver_id_;
    codes::ConfiguracionGeneradorPorticos cfg_porticos_{};
    mutable io::ResultadoImportacionCad ultimo_res_importacion_{};
    std::vector<WireframeSegment3d> preview_segments_;
};

/**
 * @brief Fase 14 (A-038 / P-15.4 / T-023): Diálogo Modal Interactivo del Generador de Pórticos
 *        (`ed3genport` en `ed3dlib.dll`).
 */
class DialogoGeneradorPorticos {
public:
    DialogoGeneradorPorticos();

    void load_from_config(const codes::ConfiguracionGeneradorPorticos& cfg);
    codes::ResumenExportacionGeneradorPorticos apply_to_obra(model::Obra& obra);

    codes::ConfiguracionGeneradorPorticos& config_mut() noexcept { return cfg_; }
    const codes::ConfiguracionGeneradorPorticos& config() const noexcept { return cfg_; }

    // Geometría de Pórticos y Vanos
    std::uint32_t numero_porticos() const noexcept {
        return std::max<std::uint32_t>(2, cfg_.num_modulos_longitudinales + 1);
    }
    void set_numero_porticos(std::uint32_t n) noexcept;

    double separacion_porticos_m() const noexcept { return cfg_.separacion_entre_porticos_m; }
    void set_separacion_porticos_m(double d_m) noexcept;

    std::size_t vano_activo_index() const noexcept { return vano_activo_idx_; }
    void set_vano_activo_index(std::size_t idx) noexcept;

    std::size_t num_vanos() const noexcept { return cfg_.vanos.size(); }
    codes::VanoPorticoSpec& vano_activo_mut() noexcept;
    const codes::VanoPorticoSpec& vano_activo() const noexcept;

    void add_vano_adosado();
    bool remove_vano_activo();

    void set_tipologia_vano_activo(codes::TipologiaVanoPortico tip) noexcept;
    void set_luz_vano_activo_m(double l_m) noexcept;
    void set_altura_pilar_izq_vano_activo_m(double h1_m) noexcept;
    void set_altura_pilar_der_vano_activo_m(double h2_m) noexcept;
    void set_altura_cumbrera_vano_activo_m(double hc_m) noexcept;

    // Cerramiento y sobrecarga gravitatoria
    bool cerramiento_cubierta() const noexcept { return cfg_.cerramiento_cubierta; }
    void set_cerramiento_cubierta(bool v) noexcept { cfg_.cerramiento_cubierta = v; }

    bool cerramiento_lateral() const noexcept { return cfg_.cerramiento_lateral; }
    void set_cerramiento_lateral(bool v) noexcept { cfg_.cerramiento_lateral = v; }

    double peso_cerramiento_cubierta_kn_m2() const noexcept { return cfg_.peso_cerramiento_cubierta_kn_m2; }
    void set_peso_cerramiento_cubierta_kn_m2(double q) noexcept { cfg_.peso_cerramiento_cubierta_kn_m2 = std::max(0.0, q); }

    double peso_cerramiento_fachada_kn_m2() const noexcept { return cfg_.peso_cerramiento_lateral_kn_m2; }
    void set_peso_cerramiento_fachada_kn_m2(double q) noexcept { cfg_.peso_cerramiento_lateral_kn_m2 = std::max(0.0, q); }

    double sobrecarga_uso_cubierta_kn_m2() const noexcept { return cfg_.sobrecarga_cubierta_kn_m2; }
    void set_sobrecarga_uso_cubierta_kn_m2(double q) noexcept { cfg_.sobrecarga_cubierta_kn_m2 = std::max(0.0, q); }

    // Correas de cubierta y fachada + predimensionamiento en vivo
    const std::string& serie_correas() const noexcept { return cfg_.correas.familia_perfil; }
    void set_serie_correas(std::string_view serie);

    const std::string& acero_correas() const noexcept { return cfg_.correas.acero_correa; }
    void set_acero_correas(std::string_view acero);

    double separacion_correas_m() const noexcept { return cfg_.correas.separacion_cubierta_m; }
    void set_separacion_correas_m(double s_m) noexcept;

    codes::TipoFijacionCorrea fijacion_correas() const noexcept { return cfg_.correas.tipo_fijacion; }
    void set_fijacion_correas(codes::TipoFijacionCorrea f) noexcept;

    std::uint32_t num_vanos_continuos_correa() const noexcept {
        return static_cast<std::uint32_t>(cfg_.correas.tipo_vano);
    }
    void set_num_vanos_continuos_correa(std::uint32_t n_vanos) noexcept;

    const codes::ResultadoDimensionamientoCorreas& resultado_correas() const noexcept { return res_correas_; }
    const codes::ResultadoDimensionamientoCorreas& dimensionar_correas_en_vivo();

    // Sobrecarga de Nieve
    bool con_sobrecarga_nieve() const noexcept { return cfg_.con_sobrecarga_nieve; }
    void set_con_sobrecarga_nieve(bool v) noexcept { cfg_.con_sobrecarga_nieve = v; dimensionar_correas_en_vivo(); }

    std::uint8_t zona_nieve() const noexcept { return cfg_.zona_climatica_nieve; }
    void set_zona_nieve(std::uint8_t z) noexcept;

    double altitud_nieve_m() const noexcept { return cfg_.altitud_emplazamiento_m; }
    void set_altitud_nieve_m(double alt_m) noexcept;

    double coef_exposicion_nieve_ce() const noexcept { return cfg_.coef_exposicion_nieve_ce; }
    void set_coef_exposicion_nieve_ce(double ce) noexcept;

    // Acción de Viento
    bool con_viento() const noexcept { return cfg_.viento.activo; }
    void set_con_viento(bool v) noexcept { cfg_.viento.activo = v; }

    codes::ZonaEolicaCte zona_viento() const noexcept { return cfg_.viento.zona_eolica; }
    void set_zona_viento(codes::ZonaEolicaCte z) noexcept;
    void set_zona_viento(std::string_view z_code) noexcept;

    codes::GradoAsperezaEntorno grado_aspereza_viento() const noexcept { return cfg_.viento.grado_aspereza; }
    void set_grado_aspereza_viento(codes::GradoAsperezaEntorno g) noexcept;
    void set_grado_aspereza_viento(std::string_view g_code) noexcept;

    bool con_huecos_presion_interior() const noexcept { return cfg_.edificio_con_huecos_abiertos; }
    void set_con_huecos_presion_interior(bool v) noexcept { cfg_.edificio_con_huecos_abiertos = v; }

    // Previsualización alámbrica 3D actualizada dinámicamente y último resumen de exportación
    const std::vector<WireframeSegment3d>& preview_wireframe_3d() const noexcept { return preview_segments_; }
    void rebuild_preview_wireframe();

    const codes::ResumenExportacionGeneradorPorticos& ultimo_resumen_exportacion() const noexcept {
        return ultimo_resumen_;
    }

    static std::string_view nombre_tipologia_vano(codes::TipologiaVanoPortico t) noexcept;
    static std::string_view nombre_fijacion_correa(codes::TipoFijacionCorrea f) noexcept;
    static std::string_view nombre_zona_viento(codes::ZonaEolicaCte z) noexcept;
    static std::string_view nombre_grado_aspereza(codes::GradoAsperezaEntorno g) noexcept;

private:
    void recalcular_sk_nieve_segun_zona_y_altitud() noexcept;

    codes::ConfiguracionGeneradorPorticos cfg_{};
    std::size_t vano_activo_idx_{0};
    codes::ResultadoDimensionamientoCorreas res_correas_{};
    codes::ResumenExportacionGeneradorPorticos ultimo_resumen_{};
    std::vector<WireframeSegment3d> preview_segments_;
};

/**
 * @brief Subdiálogo `Estados límite` (`05_dialog_step5.png`, `358x438`).
 */
class DialogoEstadosLimite {
public:
    DialogoEstadosLimite() = default;

    const RectPx& dialog_rect() const noexcept { return dialog_rect_; }
    void load_from_obra(const model::Obra& obra);
    void apply_to_obra(model::Obra& obra) const;

    model::ConfiguracionEstadosLimite& config_mut() noexcept { return config_; }
    const model::ConfiguracionEstadosLimite& config() const noexcept { return config_; }

private:
    RectPx dialog_rect_{781, 297, 358, 438};
    model::ConfiguracionEstadosLimite config_{};
};

enum class PestanaPilotesTerreno : std::uint8_t {
    PilotesHormigonArmado = 0,
    Micropilotes = 1
};

enum class SubmodalDatosGenerales : std::uint8_t {
    Ninguno = 0,
    Normas = 1,               ///< Selección de normativas por familia + asistentes normativos (CTE/CE, EC, USA)
    Madera = 2,               ///< Tipo de madera (aserrada / laminada), clase resistente (C18..GL32h) y clase de servicio
    Aluminio = 3,             ///< Aleaciones de aluminio extruido (EN AW-5083..6082) y estado de entrega
    HormigonArmado = 4,       ///< Acero de barras, características del árido, recubrimientos y mermas
    ResistenciaFuego = 5,     ///< Resistencia al fuego R15..R240, pinturas/morteros ignífugos y temp. crítica
    SismoDinamico = 6,        ///< Norma sísmica, terreno, aceleración básica ag/g, ductilidad q y modos
    HipotesisAdicionales = 7, ///< Hipótesis de carga adicionales y categorías de uso
    OpcionesCalculo = 8       ///< Opciones de Pilares, Cimentación, Vigas, Uniones (pernos) y Sistema de Unidades
};

/**
 * @brief 3. Diálogo `Obra vacía` / `Datos generales` (`04_dialog_step4.png` y `14_dialog_datos_generales.png`, `848x774`).
 */
class DialogoDatosGenerales {
public:
    DialogoDatosGenerales();

    static constexpr std::string_view kWindowClass = "CypeDialogo";
    static constexpr RgbColor kTitleBarRed{168, 32, 26};

    const RectPx& dialog_rect() const noexcept { return dialog_rect_; }
    const RectPx& boton_normas_rect() const noexcept { return boton_normas_rect_; }
    const RectPx& tab_pilotes_rect() const noexcept { return tab_pilotes_rect_; }

    bool modo_asistente_inicial() const noexcept { return modo_asistente_; }
    void set_modo_asistente_inicial(bool es_asistente) noexcept { modo_asistente_ = es_asistente; }

    PestanaPilotesTerreno pestana_terreno_activa() const noexcept { return pestana_terreno_; }
    void set_pestana_terreno_activa(PestanaPilotesTerreno tab) noexcept { pestana_terreno_ = tab; }

    SubmodalDatosGenerales submodal_activo() const noexcept { return submodal_activo_; }
    void set_submodal_activo(SubmodalDatosGenerales sub) noexcept { submodal_activo_ = sub; }

    void load_from_obra(const model::Obra& obra);
    void apply_to_obra(model::Obra& obra) const;

    model::DatosGeneralesObra& draft_mut() noexcept { return draft_; }
    const model::DatosGeneralesObra& draft() const noexcept { return draft_; }

    DialogoEstadosLimite& dialogo_estados_limite() noexcept { return dlg_estados_limite_; }
    const DialogoEstadosLimite& dialogo_estados_limite() const noexcept { return dlg_estados_limite_; }

    /// Cambia la norma de una familia y reinicia el material por defecto (`ed3matob_reinicia_*_por_cambio_norma`)
    void seleccionar_norma_familia(codes::FamiliaNormativa familia, std::string_view id_o_nombre);

    /// Aplica un conjunto coherente de normativas ("ESPANA_CE_CTE", "EUROCODIGOS", "INTERNACIONAL_USA")
    void aplicar_asistente_normativo(std::string_view preset_id);

    /// Selección de materiales por familia con sincronización en `draft_`
    void seleccionar_acero_laminado(std::string_view ref);
    void seleccionar_acero_conformado(std::string_view ref);
    void seleccionar_madera(std::string_view ref_o_desc);
    void seleccionar_clase_servicio_madera(std::string_view clase_serv);
    void seleccionar_aluminio(std::string_view ref);
    void seleccionar_hormigon_estructural(std::string_view ref);
    void seleccionar_acero_barras(std::string_view ref);
    void seleccionar_arido(std::string_view desc);
    void seleccionar_ambiente_vigas(std::string_view amb);
    void set_sismo_dinamico_activo(bool activo) noexcept;
    void set_resistencia_fuego_activa(bool activo) noexcept;

    codes::ConfiguracionSismo& config_sismo_mut() noexcept { return cfg_sismo_; }
    const codes::ConfiguracionSismo& config_sismo() const noexcept { return cfg_sismo_; }

    codes::ConfiguracionViento& config_viento_mut() noexcept { return cfg_viento_; }
    const codes::ConfiguracionViento& config_viento() const noexcept { return cfg_viento_; }

    codes::ConfiguracionResistenciaFuego& config_fuego_mut() noexcept { return cfg_fuego_; }
    const codes::ConfiguracionResistenciaFuego& config_fuego() const noexcept { return cfg_fuego_; }

    const std::vector<std::string>& botones_acciones() const noexcept { return botones_acciones_; }
    const std::vector<std::string>& botones_opciones() const noexcept { return botones_opciones_; }
    const std::vector<std::string>& catalogo_aceros_laminados() const noexcept { return cat_acero_laminado_; }
    const std::vector<std::string>& catalogo_aceros_conformados() const noexcept { return cat_acero_conformado_; }
    const std::vector<std::string>& catalogo_hormigones() const noexcept { return cat_hormigon_; }
    const std::vector<std::string>& catalogo_maderas() const noexcept { return cat_madera_; }
    const std::vector<std::string>& catalogo_aluminios() const noexcept { return cat_aluminio_; }
    const std::vector<std::string>& catalogo_aceros_barras() const noexcept { return cat_acero_barras_; }
    const std::vector<std::string>& catalogo_aridos() const noexcept { return cat_aridos_; }
    const std::vector<std::string>& catalogo_ambientes() const noexcept { return cat_ambientes_; }
    const std::vector<std::string>& catalogo_clases_servicio_madera() const noexcept { return cat_clases_servicio_madera_; }

private:
    RectPx dialog_rect_{536, 129, 848, 774};
    RectPx boton_normas_rect_{603, 176, 770, 27};
    RectPx tab_pilotes_rect_{900, 610, 479, 247};

    bool modo_asistente_{false};
    PestanaPilotesTerreno pestana_terreno_{PestanaPilotesTerreno::PilotesHormigonArmado};
    SubmodalDatosGenerales submodal_activo_{SubmodalDatosGenerales::Ninguno};
    model::DatosGeneralesObra draft_{};
    model::DatosGeneralesObra loaded_snapshot_{};
    DialogoEstadosLimite dlg_estados_limite_{};
    codes::ConfiguracionSismo cfg_sismo_{};
    codes::ConfiguracionViento cfg_viento_{};
    codes::ConfiguracionResistenciaFuego cfg_fuego_{};

    std::vector<std::string> botones_acciones_;
    std::vector<std::string> botones_opciones_;
    std::vector<std::string> cat_acero_laminado_;
    std::vector<std::string> cat_acero_conformado_;
    std::vector<std::string> cat_hormigon_;
    std::vector<std::string> cat_madera_;
    std::vector<std::string> cat_aluminio_;
    std::vector<std::string> cat_acero_barras_;
    std::vector<std::string> cat_aridos_;
    std::vector<std::string> cat_ambientes_;
    std::vector<std::string> cat_clases_servicio_madera_;
};

// ============================================================================
// Fase 14 (A-036 / P-15.2 / T-021): Diálogos Modales Interactivos de Nudos y
// Propiedades de Barras (`ed3dlib.dll`, `barra3d.dll`, `elements.dll`, `compflecha.dll`)
// ============================================================================

/**
 * @brief Diálogo modal de Vinculación Exterior de Nudo (`Nudo_Describir_Vinc_Ext` — 12 tipos de apoyo,
 *        coacciones, constantes elásticas Kx..Ktz y desplazamientos/giros prescritos).
 */
class DialogoVinculacionExteriorNudo {
public:
    DialogoVinculacionExteriorNudo() = default;

    void load_from_nudo(const model::Nudo3d& nudo, std::vector<std::uint32_t> target_ids = {});
    bool apply_to_obra(model::Obra& obra) const;

    const std::vector<std::uint32_t>& target_nudo_ids() const noexcept { return target_nudo_ids_; }
    void set_target_nudo_ids(std::vector<std::uint32_t> ids) { target_nudo_ids_ = std::move(ids); }

    model::VinculacionExterior tipo() const noexcept { return tipo_; }
    void set_tipo(model::VinculacionExterior t) noexcept;

    model::DatosVinculacionExteriorNudo& datos_mut() noexcept { return datos_; }
    const model::DatosVinculacionExteriorNudo& datos() const noexcept { return datos_; }

    static std::string_view nombre_tipo(model::VinculacionExterior t) noexcept;

private:
    std::vector<std::uint32_t> target_nudo_ids_;
    model::VinculacionExterior tipo_{model::VinculacionExterior::ArticuladoFijo};
    model::DatosVinculacionExteriorNudo datos_{model::DatosVinculacionExteriorNudo::from_tipo(model::VinculacionExterior::ArticuladoFijo)};
};

/**
 * @brief Diálogo modal de Vinculación Interior de Nudo (`Nudo_Describir_Vinc_Int` — Empotrado,
 *        Articulado, Parcialmente empotrado 0 <= alpha <= 1 y radio de dimensión finita).
 */
class DialogoVinculacionInteriorNudo {
public:
    DialogoVinculacionInteriorNudo() = default;

    void load_from_nudo(const model::Nudo3d& nudo, std::vector<std::uint32_t> target_ids = {});
    bool apply_to_obra(model::Obra& obra) const;

    const std::vector<std::uint32_t>& target_nudo_ids() const noexcept { return target_nudo_ids_; }
    void set_target_nudo_ids(std::vector<std::uint32_t> ids) { target_nudo_ids_ = std::move(ids); }

    model::TipoVinculacionInterior tipo() const noexcept { return tipo_; }
    void set_tipo(model::TipoVinculacionInterior t) noexcept;

    double grado_empotramiento() const noexcept { return grado_empotramiento_; }
    void set_grado_empotramiento(double alpha) noexcept;

    double radio_dimension_finita_m() const noexcept { return radio_dimension_finita_m_; }
    void set_radio_dimension_finita_m(double r_m) noexcept;

private:
    std::vector<std::uint32_t> target_nudo_ids_;
    model::TipoVinculacionInterior tipo_{model::TipoVinculacionInterior::Empotrado};
    double grado_empotramiento_{1.0};
    double radio_dimension_finita_m_{0.0};
};

/**
 * @brief Diálogo modal de Describir Perfil y Material de Barra (`Barra_Describir` / `Barra_DescribirMaterial`).
 */
class DialogoDescribirPerfilBarra {
public:
    DialogoDescribirPerfilBarra() = default;

    void load_from_barra(const model::Obra& obra, const model::Barra3d& barra, std::vector<std::uint32_t> target_ids = {});
    void load_defaults(const model::Obra& obra, std::string_view active_profile, std::string_view active_material);
    bool apply_to_obra(model::Obra& obra, std::string& out_active_profile, std::string& out_active_material) const;

    const std::vector<std::uint32_t>& target_barra_ids() const noexcept { return target_barra_ids_; }
    void set_target_barra_ids(std::vector<std::uint32_t> ids) { target_barra_ids_ = std::move(ids); }

    model::FamiliaMaterialPerfil familia() const noexcept { return familia_; }
    void seleccionar_familia(const model::Obra& obra, model::FamiliaMaterialPerfil fam);

    const std::string& serie() const noexcept { return serie_; }
    void seleccionar_serie(const model::Obra& obra, std::string_view serie_name);

    const std::string& perfil() const noexcept { return perfil_; }
    void seleccionar_perfil(const model::Obra& obra, std::string_view perfil_ref);

    const std::string& material() const noexcept { return material_; }
    void seleccionar_material(std::string_view mat_ref) { if (!mat_ref.empty()) material_ = std::string(mat_ref); }

    model::DisposicionCompuestaPerfil disposicion_compuesta() const noexcept { return disposicion_compuesta_; }
    void set_disposicion_compuesta(model::DisposicionCompuestaPerfil disp) noexcept { disposicion_compuesta_ = disp; }

    double separacion_perfiles_mm() const noexcept { return separacion_perfiles_mm_; }
    void set_separacion_perfiles_mm(double s_mm) noexcept { separacion_perfiles_mm_ = std::max(0.0, s_mm); }

    double separacion_presillas_m() const noexcept { return separacion_presillas_m_; }
    void set_separacion_presillas_m(double s_m) noexcept { separacion_presillas_m_ = std::max(0.05, s_m); }

    model::CartelaExtremoBarra& cartelas_mut() noexcept { return cartelas_; }
    const model::CartelaExtremoBarra& cartelas() const noexcept { return cartelas_; }

    bool es_tirante() const noexcept { return es_tirante_; }
    void set_es_tirante(bool v) noexcept { es_tirante_ = v; if (v) solo_compresion_ = false; }

    bool solo_compresion() const noexcept { return solo_compresion_; }
    void set_solo_compresion(bool v) noexcept { solo_compresion_ = v; if (v) es_tirante_ = false; }

    std::vector<std::string> list_available_series(const model::Obra& obra) const;
    std::vector<std::string> list_available_profiles(const model::Obra& obra) const;
    std::vector<std::string> list_available_materials() const;

    static std::string_view nombre_familia(model::FamiliaMaterialPerfil fam) noexcept;
    static std::string_view nombre_disposicion_compuesta(model::DisposicionCompuestaPerfil disp) noexcept;

private:
    std::vector<std::uint32_t> target_barra_ids_;
    model::FamiliaMaterialPerfil familia_{model::FamiliaMaterialPerfil::AceroLaminado};
    std::string serie_{"IPE"};
    std::string perfil_{"IPE 200"};
    std::string material_{"S275"};
    model::DisposicionCompuestaPerfil disposicion_compuesta_{model::DisposicionCompuestaPerfil::Simple};
    double separacion_perfiles_mm_{0.0};
    double separacion_presillas_m_{0.80};
    model::CartelaExtremoBarra cartelas_{};
    bool es_tirante_{false};
    bool solo_compresion_{false};
};

/**
 * @brief Diálogo modal de Disposición y Enrase de Barra (`Barra_DescribirEnrase` — ángulo de giro,
 *        9 puntos de ajuste + CDG y desplazamientos excéntricos locales dy, dz).
 */
class DialogoDisposicionBarra {
public:
    DialogoDisposicionBarra() = default;

    void load_from_barra(const model::Barra3d& barra, std::vector<std::uint32_t> target_ids = {});
    bool apply_to_obra(model::Obra& obra) const;

    const std::vector<std::uint32_t>& target_barra_ids() const noexcept { return target_barra_ids_; }
    void set_target_barra_ids(std::vector<std::uint32_t> ids) { target_barra_ids_ = std::move(ids); }

    double angulo_giro_deg() const noexcept { return angulo_giro_deg_; }
    void set_angulo_giro_deg(double deg) noexcept;

    double angulo_giro_rad() const noexcept { return disposicion_.angulo_giro_rad; }
    void set_angulo_giro_rad(double rad) noexcept;

    model::PuntoAjusteSeccion punto_ajuste() const noexcept { return disposicion_.punto_ajuste; }
    void set_punto_ajuste(model::PuntoAjusteSeccion p) noexcept { disposicion_.punto_ajuste = p; }

    model::DisposicionSeccionBarra& disposicion_mut() noexcept { return disposicion_; }
    const model::DisposicionSeccionBarra& disposicion() const noexcept { return disposicion_; }

    static std::string_view nombre_punto_ajuste(model::PuntoAjusteSeccion p) noexcept;

private:
    std::vector<std::uint32_t> target_barra_ids_;
    double angulo_giro_deg_{0.0};
    model::DisposicionSeccionBarra disposicion_{};
};

/**
 * @brief Diálogo modal de Pandeo de Barra (`Barra_Pandeo` — coeficientes beta_xy, beta_xz o longitudes
 *        efectivas Lk_xy, Lk_xz y botón de cálculo automático traslacional/intraslacional).
 */
class DialogoPandeoBarra {
public:
    DialogoPandeoBarra() = default;

    void load_from_barra(const model::Barra3d& barra, std::vector<std::uint32_t> target_ids = {});
    bool apply_to_obra(model::Obra& obra) const;
    void calcular_automatico(model::Obra& obra, bool traslacional_xy, bool traslacional_xz);

    const std::vector<std::uint32_t>& target_barra_ids() const noexcept { return target_barra_ids_; }
    void set_target_barra_ids(std::vector<std::uint32_t> ids) { target_barra_ids_ = std::move(ids); }

    model::DatosPandeoBarra& datos_mut() noexcept { return datos_; }
    const model::DatosPandeoBarra& datos() const noexcept { return datos_; }

private:
    std::vector<std::uint32_t> target_barra_ids_;
    model::DatosPandeoBarra datos_{};
};

/**
 * @brief Diálogo modal de Pandeo Lateral de Barra (`Barra_Pandeo_Lateral` — beta_LT / Lc para ala
 *        superior e inferior y factor de momento crítico C1).
 */
class DialogoPandeoLateralBarra {
public:
    DialogoPandeoLateralBarra() = default;

    void load_from_barra(const model::Barra3d& barra, std::vector<std::uint32_t> target_ids = {});
    bool apply_to_obra(model::Obra& obra) const;

    const std::vector<std::uint32_t>& target_barra_ids() const noexcept { return target_barra_ids_; }
    void set_target_barra_ids(std::vector<std::uint32_t> ids) { target_barra_ids_ = std::move(ids); }

    model::DatosPandeoLateralBarra& datos_mut() noexcept { return datos_; }
    const model::DatosPandeoLateralBarra& datos() const noexcept { return datos_; }

private:
    std::vector<std::uint32_t> target_barra_ids_;
    model::DatosPandeoLateralBarra datos_{};
};

/**
 * @brief Diálogo modal de Flecha Límite de Barra (`Barra_Flecha_Limite` — límites relativos L/N
 *        instantánea, activa y total a plazo infinito, límite absoluto en mm y medición secante/tangente).
 */
class DialogoFlechaLimiteBarra {
public:
    DialogoFlechaLimiteBarra() = default;

    void load_from_barra(const model::Barra3d& barra, std::vector<std::uint32_t> target_ids = {});
    bool apply_to_obra(model::Obra& obra) const;

    const std::vector<std::uint32_t>& target_barra_ids() const noexcept { return target_barra_ids_; }
    void set_target_barra_ids(std::vector<std::uint32_t> ids) { target_barra_ids_ = std::move(ids); }

    model::DatosFlechaBarra& datos_mut() noexcept { return datos_; }
    const model::DatosFlechaBarra& datos() const noexcept { return datos_; }

private:
    std::vector<std::uint32_t> target_barra_ids_;
    model::DatosFlechaBarra datos_{};
};

/**
 * @brief Diálogo modal de Empotramiento y Articulaciones en Extremos de Barra (`Barra_Articular` /
 *        `Barra_Empotramiento_Extremos_Pieza` — coeficientes 0 <= e <= 1 y rigideces rotacionales K_theta_y, K_theta_z).
 */
class DialogoEmpotramientoBarra {
public:
    DialogoEmpotramientoBarra() = default;

    void load_from_barra(const model::Barra3d& barra, std::vector<std::uint32_t> target_ids = {});
    bool apply_to_obra(model::Obra& obra) const;

    const std::vector<std::uint32_t>& target_barra_ids() const noexcept { return target_barra_ids_; }
    void set_target_barra_ids(std::vector<std::uint32_t> ids) { target_barra_ids_ = std::move(ids); }

    model::EmpotramientoExtremosBarra& datos_mut() noexcept { return datos_; }
    const model::EmpotramientoExtremosBarra& datos() const noexcept { return datos_; }

    void articular_extremo_inicial() noexcept;
    void articular_extremo_final() noexcept;
    void empotrar_ambos_extremos() noexcept;

private:
    std::vector<std::uint32_t> target_barra_ids_;
    model::EmpotramientoExtremosBarra datos_{};
};

// ============================================================================
// Fase 14 (A-037 / P-15.3 / T-022): Diálogos Modales Interactivos de Cargas
// (`ed3dlib.dll`, `calcesf.dll`, `panyos3d.dll`, `ghipocal.dll`)
// ============================================================================

enum class ModoDialogoCarga : std::uint8_t {
    NuevaCarga = 0,
    EditarCarga = 1,
    CambiarHipotesis = 2,
    DesplazamientosPrescritos = 3
};

/**
 * @brief Diálogo modal de Cargas en Nudos (`Carga_nudo_nueva_carga`, `Carga_nudo_editar_carga`,
 *        `Carga_nudo_desp_y_giros_prescritos`, `Editar_hipotesis_carga_nudo`).
 */
class DialogoCargaNudo {
public:
    DialogoCargaNudo() = default;

    void load_for_nudo(
        const model::Obra& obra,
        std::uint32_t nudo_id,
        ModoDialogoCarga modo = ModoDialogoCarga::NuevaCarga,
        std::vector<std::uint32_t> target_ids = {}
    );
    bool apply_to_obra(model::Obra& obra) const;

    const std::vector<std::uint32_t>& target_nudo_ids() const noexcept { return target_nudo_ids_; }
    void set_target_nudo_ids(std::vector<std::uint32_t> ids) { target_nudo_ids_ = std::move(ids); }

    ModoDialogoCarga modo() const noexcept { return modo_; }
    void set_modo(ModoDialogoCarga m) noexcept;

    std::uint32_t editing_carga_id() const noexcept { return editing_carga_id_; }
    void set_editing_carga_id(std::uint32_t cid) noexcept { editing_carga_id_ = cid; }

    std::uint32_t hipotesis_id() const noexcept { return carga_.hipotesis_id; }
    void set_hipotesis_id(std::uint32_t hid) noexcept { carga_.hipotesis_id = hid; }
    void seleccionar_hipotesis_por_codigo(const model::Obra& obra, std::string_view codigo_o_texto);

    model::CargaPuntualNudo& carga_mut() noexcept { return carga_; }
    const model::CargaPuntualNudo& carga() const noexcept { return carga_; }

    const core::Vec3d& fuerzas_kn() const noexcept { return carga_.fuerzas_kn; }
    void set_fuerzas_kn(const core::Vec3d& f) noexcept { carga_.fuerzas_kn = f; }

    const core::Vec3d& momentos_knm() const noexcept { return carga_.momentos_knm; }
    void set_momentos_knm(const core::Vec3d& m) noexcept { carga_.momentos_knm = m; }

    bool tiene_desplazamiento_prescrito() const noexcept { return carga_.tiene_desplazamiento_prescrito; }
    void set_tiene_desplazamiento_prescrito(bool v) noexcept { carga_.tiene_desplazamiento_prescrito = v; }

    const core::Vec3d& desp_prescrito_m() const noexcept { return carga_.desp_prescrito_m; }
    void set_desp_prescrito_m(const core::Vec3d& d) noexcept {
        carga_.desp_prescrito_m = d;
        carga_.tiene_desplazamiento_prescrito = true;
    }

    const core::Vec3d& giro_prescrito_rad() const noexcept { return carga_.giro_prescrito_rad; }
    void set_giro_prescrito_rad(const core::Vec3d& g) noexcept {
        carga_.giro_prescrito_rad = g;
        carga_.tiene_desplazamiento_prescrito = true;
    }

    static std::vector<std::string> list_hipotesis_labels(const model::Obra& obra);
    std::string current_hipotesis_label(const model::Obra& obra) const;

private:
    std::vector<std::uint32_t> target_nudo_ids_;
    ModoDialogoCarga modo_{ModoDialogoCarga::NuevaCarga};
    std::uint32_t editing_carga_id_{0};
    model::CargaPuntualNudo carga_{};
};

/**
 * @brief Diálogo modal de Cargas en Barras (`Carga_barra_nueva_carga`, `Carga_barra_editar_carga`,
 *        `Editar_hipotesis_cargas_barras`).
 */
class DialogoCargaBarra {
public:
    DialogoCargaBarra() = default;

    void load_for_barra(
        const model::Obra& obra,
        std::uint32_t barra_id,
        ModoDialogoCarga modo = ModoDialogoCarga::NuevaCarga,
        std::vector<std::uint32_t> target_ids = {}
    );
    bool apply_to_obra(model::Obra& obra) const;

    const std::vector<std::uint32_t>& target_barra_ids() const noexcept { return target_barra_ids_; }
    void set_target_barra_ids(std::vector<std::uint32_t> ids) { target_barra_ids_ = std::move(ids); }

    ModoDialogoCarga modo() const noexcept { return modo_; }
    void set_modo(ModoDialogoCarga m) noexcept { modo_ = m; }

    std::uint32_t editing_carga_id() const noexcept { return editing_carga_id_; }
    void set_editing_carga_id(std::uint32_t cid) noexcept { editing_carga_id_ = cid; }

    std::uint32_t hipotesis_id() const noexcept { return carga_.hipotesis_id; }
    void set_hipotesis_id(std::uint32_t hid) noexcept { carga_.hipotesis_id = hid; }
    void seleccionar_hipotesis_por_codigo(const model::Obra& obra, std::string_view codigo_o_texto);

    model::TipoCargaBarra tipo() const noexcept { return carga_.tipo; }
    void set_tipo(model::TipoCargaBarra t) noexcept;

    model::SistemaEjesCarga sistema_ejes() const noexcept { return carga_.sistema_ejes; }
    void set_sistema_ejes(model::SistemaEjesCarga s) noexcept;

    double q_ini_kn_m() const noexcept { return carga_.q_ini_kn_m; }
    void set_q_ini_kn_m(double q) noexcept;

    double q_fin_kn_m() const noexcept { return carga_.q_fin_kn_m; }
    void set_q_fin_kn_m(double q) noexcept { carga_.q_fin_kn_m = q; }

    double x_ini_rel() const noexcept { return carga_.x_ini_rel; }
    void set_x_ini_rel(double x) noexcept;

    double x_fin_rel() const noexcept { return carga_.x_fin_rel; }
    void set_x_fin_rel(double x) noexcept;

    const core::Vec3d& direccion() const noexcept { return carga_.direccion; }
    void set_direccion(const core::Vec3d& dir) noexcept;

    double delta_temp_uniforme_c() const noexcept { return carga_.delta_temp_uniforme_c; }
    void set_delta_temp_uniforme_c(double dt) noexcept { carga_.delta_temp_uniforme_c = dt; }

    double delta_temp_gradiente_c() const noexcept { return carga_.delta_temp_gradiente_c; }
    void set_delta_temp_gradiente_c(double dt) noexcept { carga_.delta_temp_gradiente_c = dt; }

    double axil_pretensado_kn() const noexcept { return carga_.axil_pretensado_kn; }
    void set_axil_pretensado_kn(double np) noexcept { carga_.axil_pretensado_kn = np; }

    double excentricidad_pretensado_m() const noexcept { return carga_.excentricidad_pretensado_m; }
    void set_excentricidad_pretensado_m(double ep) noexcept { carga_.excentricidad_pretensado_m = ep; }

    model::CargaLinealBarra& carga_mut() noexcept { return carga_; }
    const model::CargaLinealBarra& carga() const noexcept { return carga_; }

    std::string current_hipotesis_label(const model::Obra& obra) const;
    static std::string_view nombre_tipo(model::TipoCargaBarra t) noexcept;
    static std::string_view nombre_sistema_ejes(model::SistemaEjesCarga s) noexcept;

private:
    std::vector<std::uint32_t> target_barra_ids_;
    ModoDialogoCarga modo_{ModoDialogoCarga::NuevaCarga};
    std::uint32_t editing_carga_id_{0};
    model::CargaLinealBarra carga_{};
};

/**
 * @brief Diálogo modal de Cargas Superficiales en Paños (`nueva_superficie_carga`,
 *        `editar_superficie_carga`, `Editar_hipotesis_superficie_carga`).
 */
class DialogoCargaSuperficialPanyo {
public:
    DialogoCargaSuperficialPanyo() = default;

    void load_for_panyo(
        const model::Obra& obra,
        std::uint32_t panyo_id,
        ModoDialogoCarga modo = ModoDialogoCarga::NuevaCarga,
        std::vector<std::uint32_t> target_ids = {},
        bool editar_propiedades_panyo = false
    );
    bool apply_to_obra(model::Obra& obra);

    const std::vector<std::uint32_t>& target_panyo_ids() const noexcept { return target_panyo_ids_; }
    void set_target_panyo_ids(std::vector<std::uint32_t> ids) { target_panyo_ids_ = std::move(ids); }

    ModoDialogoCarga modo() const noexcept { return modo_; }
    void set_modo(ModoDialogoCarga m) noexcept { modo_ = m; }

    std::uint32_t editing_carga_id() const noexcept { return editing_carga_id_; }
    void set_editing_carga_id(std::uint32_t cid) noexcept { editing_carga_id_ = cid; }

    std::uint32_t hipotesis_id() const noexcept { return carga_.hipotesis_id; }
    void set_hipotesis_id(std::uint32_t hid) noexcept { carga_.hipotesis_id = hid; }
    void seleccionar_hipotesis_por_codigo(const model::Obra& obra, std::string_view codigo_o_texto);

    double valor_kn_m2() const noexcept { return carga_.valor_kn_m2; }
    void set_valor_kn_m2(double q) noexcept { carga_.valor_kn_m2 = q; aplicar_carga_al_aceptar_ = true; }

    bool en_ejes_locales_panyo() const noexcept { return carga_.en_ejes_locales_panyo; }
    void set_en_ejes_locales_panyo(bool loc) noexcept {
        carga_.en_ejes_locales_panyo = loc;
        carga_.sistema_ejes = loc ? model::SistemaEjesCarga::LocalesElemento : model::SistemaEjesCarga::Generales;
    }

    model::SistemaEjesCarga sistema_ejes() const noexcept { return carga_.sistema_ejes; }
    void set_sistema_ejes(model::SistemaEjesCarga s) noexcept {
        carga_.sistema_ejes = s;
        carga_.en_ejes_locales_panyo = (s == model::SistemaEjesCarga::LocalesElemento);
    }

    const core::Vec3d& direccion() const noexcept { return carga_.direccion; }
    void set_direccion(const core::Vec3d& dir) noexcept;

    model::AmbitoCargaSuperficial ambito() const noexcept { return carga_.ambito; }
    void set_ambito(model::AmbitoCargaSuperficial amb) noexcept { carga_.ambito = amb; aplicar_carga_al_aceptar_ = true; }

    bool es_variable() const noexcept { return carga_.es_variable; }
    void set_es_variable(bool var) noexcept {
        carga_.es_variable = var;
        if (var && carga_.modo_ley_variable == model::ModoLeyVariableCargaSuperficial::Uniforme) {
            carga_.modo_ley_variable = model::ModoLeyVariableCargaSuperficial::DosBordesBanda;
        } else if (!var) {
            carga_.modo_ley_variable = model::ModoLeyVariableCargaSuperficial::Uniforme;
        }
        aplicar_carga_al_aceptar_ = true;
    }

    model::ModoLeyVariableCargaSuperficial modo_ley_variable() const noexcept { return carga_.modo_ley_variable; }
    void set_modo_ley_variable(model::ModoLeyVariableCargaSuperficial m) noexcept {
        carga_.modo_ley_variable = m;
        carga_.es_variable = (m != model::ModoLeyVariableCargaSuperficial::Uniforme);
        aplicar_carga_al_aceptar_ = true;
    }

    double valor_q2_kn_m2() const noexcept { return carga_.valor_q2_kn_m2; }
    void set_valor_q2_kn_m2(double q2) noexcept { carga_.valor_q2_kn_m2 = q2; aplicar_carga_al_aceptar_ = true; }

    double valor_q3_kn_m2() const noexcept { return carga_.valor_q3_kn_m2; }
    void set_valor_q3_kn_m2(double q3) noexcept { carga_.valor_q3_kn_m2 = q3; aplicar_carga_al_aceptar_ = true; }

    void set_banda_oblicua(
        const core::Vec3d& punto_a,
        const core::Vec3d& punto_b,
        double ancho_izq_m,
        double ancho_der_m,
        bool variar_transversal = false
    ) noexcept;

    void set_limites_zona_locales(double u_min_m, double u_max_m, double v_min_m, double v_max_m) noexcept;
    void set_coeficientes_lineales(double a, double b, double c = 0.0, bool globales_xy = true) noexcept;

    // Fase 23 (A-064): Propiedades del Paño (`editar_panyo`, `seleccionar_direcc_panyo`, `activar_desactivar_cargas_superf_barra`)
    bool modificar_propiedades_panyo() const noexcept { return modificar_propiedades_panyo_; }
    void set_modificar_propiedades_panyo(bool v) noexcept { modificar_propiedades_panyo_ = v; }

    bool aplicar_carga_al_aceptar() const noexcept { return aplicar_carga_al_aceptar_; }
    void set_aplicar_carga_al_aceptar(bool v) noexcept { aplicar_carga_al_aceptar_ = v; }

    const std::string& referencia_panyo() const noexcept { return referencia_panyo_; }
    void set_referencia_panyo(std::string ref) { referencia_panyo_ = std::move(ref); modificar_propiedades_panyo_ = true; }

    model::TipoRepartoPanyo tipo_reparto_panyo() const noexcept { return tipo_reparto_panyo_; }
    void set_tipo_reparto_panyo(model::TipoRepartoPanyo t) noexcept { tipo_reparto_panyo_ = t; modificar_propiedades_panyo_ = true; }

    const core::Vec3d& direccion_reparto_panyo() const noexcept { return direccion_reparto_panyo_; }
    void set_direccion_reparto_panyo(const core::Vec3d& d) noexcept;
    void seleccionar_direccion_reparto_por_arista(const model::Obra& obra, std::size_t arista_idx);

    const std::vector<std::uint32_t>& barras_candidatas_panyo() const noexcept { return barras_candidatas_panyo_; }
    const std::vector<std::uint32_t>& barras_excluidas_panyo() const noexcept { return barras_excluidas_panyo_; }
    bool es_barra_excluida(std::uint32_t barra_id) const noexcept;
    void toggle_barra_excluida(std::uint32_t barra_id);

    const model::VerificacionEquilibrioRepartoPanyo& ultimo_equilibrio() const noexcept { return ultimo_equilibrio_; }

    model::CargaSuperficialPanyo& carga_mut() noexcept { return carga_; }
    const model::CargaSuperficialPanyo& carga() const noexcept { return carga_; }

    std::string current_hipotesis_label(const model::Obra& obra) const;
    static std::string_view nombre_ambito(model::AmbitoCargaSuperficial amb) noexcept;
    static std::string_view nombre_modo_ley_variable(model::ModoLeyVariableCargaSuperficial m) noexcept;

private:
    std::vector<std::uint32_t> target_panyo_ids_;
    ModoDialogoCarga modo_{ModoDialogoCarga::NuevaCarga};
    std::uint32_t editing_carga_id_{0};
    model::CargaSuperficialPanyo carga_{};
    bool modificar_propiedades_panyo_{false};
    bool aplicar_carga_al_aceptar_{true};
    std::string referencia_panyo_{"Paño 1"};
    model::TipoRepartoPanyo tipo_reparto_panyo_{model::TipoRepartoPanyo::Unidireccional};
    core::Vec3d direccion_reparto_panyo_{1.0, 0.0, 0.0};
    std::vector<std::uint32_t> barras_candidatas_panyo_;
    std::vector<std::uint32_t> barras_excluidas_panyo_;
    model::VerificacionEquilibrioRepartoPanyo ultimo_equilibrio_{};
};

/**
 * @brief Diálogo modal de Cargas en Láminas (`nueva_carga_lamina`, `editar_carga_lamina`,
 *        `editar_hipotesis_cargas_laminas`).
 */
class DialogoCargaLamina {
public:
    DialogoCargaLamina() = default;

    void load_for_lamina(
        const model::Obra& obra,
        std::uint32_t lamina_id,
        ModoDialogoCarga modo = ModoDialogoCarga::NuevaCarga,
        std::vector<std::uint32_t> target_ids = {}
    );
    bool apply_to_obra(model::Obra& obra) const;

    const std::vector<std::uint32_t>& target_lamina_ids() const noexcept { return target_lamina_ids_; }
    void set_target_lamina_ids(std::vector<std::uint32_t> ids) { target_lamina_ids_ = std::move(ids); }

    ModoDialogoCarga modo() const noexcept { return modo_; }
    void set_modo(ModoDialogoCarga m) noexcept { modo_ = m; }

    std::uint32_t editing_carga_id() const noexcept { return editing_carga_id_; }
    void set_editing_carga_id(std::uint32_t cid) noexcept { editing_carga_id_ = cid; }

    std::uint32_t hipotesis_id() const noexcept { return carga_.hipotesis_id; }
    void set_hipotesis_id(std::uint32_t hid) noexcept { carga_.hipotesis_id = hid; }
    void seleccionar_hipotesis_por_codigo(const model::Obra& obra, std::string_view codigo_o_texto);

    model::TipoCargaLamina tipo() const noexcept { return carga_.tipo; }
    void set_tipo(model::TipoCargaLamina t) noexcept { carga_.tipo = t; }

    model::SistemaEjesCarga sistema_ejes() const noexcept { return carga_.sistema_ejes; }
    void set_sistema_ejes(model::SistemaEjesCarga s) noexcept { carga_.sistema_ejes = s; }

    double valor_kn_m2_o_kn() const noexcept { return carga_.valor_kn_m2_o_kn; }
    void set_valor_kn_m2_o_kn(double q) noexcept { carga_.valor_kn_m2_o_kn = q; }

    const core::Vec3d& direccion() const noexcept { return carga_.direccion; }
    void set_direccion(const core::Vec3d& dir) noexcept;

    double delta_temp_uniforme_c() const noexcept { return carga_.delta_temp_uniforme_c; }
    void set_delta_temp_uniforme_c(double dt) noexcept { carga_.delta_temp_uniforme_c = dt; }

    double delta_temp_gradiente_c() const noexcept { return carga_.delta_temp_gradiente_c; }
    void set_delta_temp_gradiente_c(double dt) noexcept { carga_.delta_temp_gradiente_c = dt; }

    model::CargaLamina3d& carga_mut() noexcept { return carga_; }
    const model::CargaLamina3d& carga() const noexcept { return carga_; }

    std::string current_hipotesis_label(const model::Obra& obra) const;
    static std::string_view nombre_tipo(model::TipoCargaLamina t) noexcept;

private:
    std::vector<std::uint32_t> target_lamina_ids_;
    ModoDialogoCarga modo_{ModoDialogoCarga::NuevaCarga};
    std::uint32_t editing_carga_id_{0};
    model::CargaLamina3d carga_{};
};

// ============================================================================
// FASE 14 (A-039 / P-15.5 / T-024): Diálogos Modales Interactivos de Consulta
// de Resultados 3D, Edición Modal de Zapatas/Placas de Anclaje y Exportación a
// Disco (`GetSaveFileNameW`)
// ============================================================================

/**
 * @brief Diálogo modal interactivo de Consulta de Resultados 3D
 * (`Calculo_esfuerzos3D` / `ActiveModalDialog::ConsultaResultados3d`):
 * permite seleccionar Hipótesis o Combinación activa (`ELU`, `ELS`, `Sismo`),
 * ley de esfuerzo en barras ($N, T_y, T_z, M_t, M_y, M_z$ y envolventes máx/mín),
 * magnitud de isovalores en láminas (Von Mises, esfuerzos unitarios,
 * desplazamientos, cuantías Wood-Armer), factor de escala de deformada 3D,
 * activación de reacciones en apoyos y coloreado por porcentaje de
 * aprovechamiento, actualizando en vivo `ResultsVisualizationEngine` sobre
 * `CypeAreaDibujo`.
 */
class DialogoConsultaResultados3d {
public:
    static constexpr int kWidthPx  = 780;
    static constexpr int kHeightPx = 560;

    void sync_with_results(const model::Obra& obra,
                           const solver::SolverSummary& solver_results);

    cad::ModoOrigenDeformada origen_caso() const noexcept { return origen_caso_; }
    void set_origen_caso(cad::ModoOrigenDeformada o) noexcept { origen_caso_ = o; }

    std::uint32_t caso_o_combinacion_id() const noexcept { return caso_o_combinacion_id_; }
    void set_caso_o_combinacion_id(std::uint32_t cid) noexcept { caso_o_combinacion_id_ = cid; }

    void seleccionar_combinacion_tipo(const model::Obra& obra,
                                      const solver::SolverSummary& solver_results,
                                      std::string_view tipo_elu_els_sismo);

    cad::ComponenteEsfuerzoBarra componente_esfuerzo_barra() const noexcept {
        return componente_esfuerzo_barra_;
    }
    void set_componente_esfuerzo_barra(cad::ComponenteEsfuerzoBarra c) noexcept {
        componente_esfuerzo_barra_ = c;
    }

    bool usar_envolvente_barras() const noexcept { return usar_envolvente_barras_; }
    void set_usar_envolvente_barras(bool env) noexcept { usar_envolvente_barras_ = env; }

    cad::MagnitudIsovalorLamina magnitud_isovalor_lamina() const noexcept {
        return magnitud_isovalor_lamina_;
    }
    void set_magnitud_isovalor_lamina(cad::MagnitudIsovalorLamina m) noexcept {
        magnitud_isovalor_lamina_ = m;
    }

    cad::ComponenteColorDeformada componente_color_deformada() const noexcept {
        return componente_color_deformada_;
    }
    void set_componente_color_deformada(cad::ComponenteColorDeformada c) noexcept {
        componente_color_deformada_ = c;
    }

    double factor_escala_deformada() const noexcept { return factor_escala_deformada_; }
    void set_factor_escala_deformada(double f) noexcept;

    double factor_escala_diagramas() const noexcept { return factor_escala_diagramas_; }
    void set_factor_escala_diagramas(double f) noexcept;

    bool mostrar_deformada_3d() const noexcept { return mostrar_deformada_3d_; }
    void set_mostrar_deformada_3d(bool v) noexcept { mostrar_deformada_3d_ = v; }

    bool mostrar_diagramas_barras() const noexcept { return mostrar_diagramas_barras_; }
    void set_mostrar_diagramas_barras(bool v) noexcept { mostrar_diagramas_barras_ = v; }

    bool mostrar_isovalores_laminas() const noexcept { return mostrar_isovalores_laminas_; }
    void set_mostrar_isovalores_laminas(bool v) noexcept { mostrar_isovalores_laminas_ = v; }

    bool mostrar_reacciones_apoyos() const noexcept { return mostrar_reacciones_apoyos_; }
    void set_mostrar_reacciones_apoyos(bool v) noexcept { mostrar_reacciones_apoyos_ = v; }

    bool colorear_por_aprovechamiento() const noexcept { return colorear_por_aprovechamiento_; }
    void set_colorear_por_aprovechamiento(bool v) noexcept { colorear_por_aprovechamiento_ = v; }

    bool suavizar_isovalores_en_nudos() const noexcept { return suavizar_isovalores_en_nudos_; }
    void set_suavizar_isovalores_en_nudos(bool v) noexcept { suavizar_isovalores_en_nudos_ = v; }

    std::string current_case_label(const model::Obra& obra,
                                   const solver::SolverSummary& solver_results) const;

    bool apply_to_visualization(
        const model::Obra& obra,
        const solver::SolverSummary& solver_results,
        const codes::ResumenComprobacionObra& design_summary,
        cad::EscenaDeformada3d& out_deformed,
        std::vector<cad::DiagramaEsfuerzoBarra3d>& out_bar_diagrams,
        cad::MapaIsovaloresLamina3d& out_shell_isovalues,
        std::vector<cad::VectorReaccionApoyo3d>& out_support_reactions,
        std::vector<cad::ColorAprovechamientoBarra3d>& out_utilization_colors) const;

private:
    cad::ModoOrigenDeformada origen_caso_{cad::ModoOrigenDeformada::HipotesisSimple};
    std::uint32_t caso_o_combinacion_id_{1};
    cad::ComponenteEsfuerzoBarra componente_esfuerzo_barra_{cad::ComponenteEsfuerzoBarra::Flector_My};
    bool usar_envolvente_barras_{false};
    cad::MagnitudIsovalorLamina magnitud_isovalor_lamina_{cad::MagnitudIsovalorLamina::Tension_VonMises_Max};
    cad::ComponenteColorDeformada componente_color_deformada_{cad::ComponenteColorDeformada::DesplazamientoTotal_U};
    double factor_escala_deformada_{50.0};
    double factor_escala_diagramas_{0.15};
    bool mostrar_deformada_3d_{true};
    bool mostrar_diagramas_barras_{true};
    bool mostrar_isovalores_laminas_{true};
    bool mostrar_reacciones_apoyos_{true};
    bool colorear_por_aprovechamiento_{true};
    bool suavizar_isovalores_en_nudos_{true};
};

/**
 * @brief Tipo de elemento de cimentación editado en `DialogoEdicionElementoCimentacion`.
 */
enum class ModoElementoCimentacionModal : std::uint8_t {
    Zapata = 0,          ///< `editar_zapata`
    Encepado = 1,        ///< `editar_encepado`
    VigaCimentacion = 2  ///< `editar_viga_atado` / `editar_viga_centradora`
};

/**
 * @brief Diálogo modal interactivo de edición, comprobación y dimensionamiento
 * en vivo de Zapatas, Encepados y Vigas de atado/centradoras en la solapa
 * Cimentación (`ActiveModalDialog::EdicionElementoCimentacion`).
 */
class DialogoEdicionElementoCimentacion {
public:
    static constexpr int kWidthPx  = 740;
    static constexpr int kHeightPx = 540;

    void load_zapata(const model::Obra& obra,
                     const foundation::ModeloCompletoCimentacion& fm,
                     std::uint32_t zapata_id);
    void load_encepado(const model::Obra& obra,
                       const foundation::ModeloCompletoCimentacion& fm,
                       std::uint32_t encepado_id);
    void load_viga(const model::Obra& obra,
                   const foundation::ModeloCompletoCimentacion& fm,
                   std::uint32_t viga_id);

    ModoElementoCimentacionModal modo() const noexcept { return modo_; }
    std::uint32_t element_id() const noexcept { return element_id_; }

    foundation::ZapataCimentacion& zapata_mut() noexcept { return zapata_; }
    const foundation::ZapataCimentacion& zapata() const noexcept { return zapata_; }

    foundation::EncepadoCimentacion& encepado_mut() noexcept { return encepado_; }
    const foundation::EncepadoCimentacion& encepado() const noexcept { return encepado_; }

    foundation::VigaCimentacion& viga_mut() noexcept { return viga_; }
    const foundation::VigaCimentacion& viga() const noexcept { return viga_; }

    const foundation::ResultadoComprobacionZapata& resultado_zapata() const noexcept { return res_zapata_; }
    const foundation::ResultadoComprobacionEncepado& resultado_encepado() const noexcept { return res_encepado_; }
    const foundation::ResultadoComprobacionVigaCimentacion& resultado_viga() const noexcept { return res_viga_; }

    // Setters geométricos y de armado para Zapata
    void set_dimensiones_zapata_m(double ancho_x_m, double largo_y_m, double canto_h_m) noexcept;
    void set_armado_zapata(std::uint32_t n_barras_x, double diam_x_mm,
                           std::uint32_t n_barras_y, double diam_y_mm) noexcept;
    void set_tension_admisible_terreno_kpa(double q_adm_kpa) noexcept;
    double tension_admisible_terreno_kpa() const noexcept { return tension_adm_kpa_override_; }

    // Setters geométricos y de armado para Encepado
    void set_dimensiones_encepado_m(double ancho_x_m, double largo_y_m, double canto_h_m) noexcept;
    void set_tipo_encepado(foundation::TipoEncepado tipo) noexcept;
    void set_armado_tirante_encepado(std::uint32_t n_barras, double diam_mm) noexcept;

    // Setters geométricos y de armado para Viga de atado/centradora
    void set_dimensiones_viga_m(double ancho_b_m, double canto_h_m) noexcept;
    void set_armado_viga(std::uint32_t n_sup, double diam_sup_mm,
                         std::uint32_t n_inf, double diam_inf_mm,
                         double diam_estribos_mm, double sep_estribos_m) noexcept;

    // Comprobación y dimensionamiento en vivo usando FoundationEngine
    bool comprobar_en_vivo(const model::Obra& obra,
                           const solver::SolverSummary& solver_results);
    bool dimensionar_en_vivo(const model::Obra& obra,
                             const solver::SolverSummary& solver_results);

    // Aplica los cambios al modelo de cimentación y a la obra
    bool apply_to_foundation(model::Obra& obra,
                             foundation::ModeloCompletoCimentacion& fm) const;

    const std::string& diagnostico_en_vivo() const noexcept { return diagnostico_en_vivo_; }
    double aprovechamiento_actual() const noexcept;
    bool cumple_actual() const noexcept;

private:
    void sync_diagnostico();

    ModoElementoCimentacionModal modo_{ModoElementoCimentacionModal::Zapata};
    std::uint32_t element_id_{0};
    foundation::ZapataCimentacion zapata_{};
    foundation::EncepadoCimentacion encepado_{};
    foundation::VigaCimentacion viga_{};
    foundation::ResultadoComprobacionZapata res_zapata_{};
    foundation::ResultadoComprobacionEncepado res_encepado_{};
    foundation::ResultadoComprobacionVigaCimentacion res_viga_{};
    double tension_adm_kpa_override_{200.0};
    std::string diagnostico_en_vivo_;
};

/**
 * @brief Diálogo modal interactivo de edición, comprobación y dimensionamiento
 * en vivo de Placas de Anclaje (`PlacasAnclaje_Editar` / `Placas_Anclaje_editar`
 * / `ActiveModalDialog::EdicionPlacaAnclaje`).
 */
class DialogoEdicionPlacaAnclaje {
public:
    static constexpr int kWidthPx  = 720;
    static constexpr int kHeightPx = 530;

    void load_from_baseplate(const model::Obra& obra,
                             const std::vector<connections::PlacaAnclaje3d>& baseplates,
                             std::uint32_t nudo_o_placa_id);

    connections::PlacaAnclaje3d& placa_mut() noexcept { return placa_; }
    const connections::PlacaAnclaje3d& placa() const noexcept { return placa_; }

    void set_dimensiones_placa_mm(double ancho_x_mm, double largo_y_mm, double espesor_mm) noexcept;
    void set_acero_placa(std::string_view acero, double fy_mpa, double fu_mpa) noexcept;
    void set_pernos(std::uint32_t num_pernos, double diametro_mm,
                    double longitud_anclaje_mm,
                    connections::TipoTerminacionPerno tipo = connections::TipoTerminacionPerno::Patilla90Grados) noexcept;
    void set_con_rigidizadores(bool activos, double espesor_rig_mm = 10.0, double altura_rig_mm = 120.0) noexcept;
    void set_gargantas_soldadura_mm(double a_alas_mm, double a_alma_mm) noexcept;

    std::uint32_t num_pernos_edicion() const noexcept { return num_pernos_edicion_; }
    double diametro_perno_mm() const noexcept { return diametro_perno_mm_; }
    double longitud_perno_mm() const noexcept { return longitud_perno_mm_; }
    bool tiene_rigidizadores() const noexcept { return !placa_.rigidizadores.empty(); }
    double espesor_rigidizador_mm() const noexcept { return espesor_rig_edicion_mm_; }
    double altura_rigidizador_mm() const noexcept { return altura_rig_edicion_mm_; }

    bool comprobar_en_vivo(const model::Obra& obra,
                           const solver::SolverSummary& solver_results);
    bool dimensionar_en_vivo(const model::Obra& obra,
                             const solver::SolverSummary& solver_results);

    bool apply_to_baseplates(std::vector<connections::PlacaAnclaje3d>& baseplates) const;

    const std::string& diagnostico_en_vivo() const noexcept { return diagnostico_en_vivo_; }

private:
    void rebuild_pernos_grid() noexcept;
    void sync_diagnostico();

    connections::PlacaAnclaje3d placa_{};
    std::uint32_t num_pernos_edicion_{4};
    double diametro_perno_mm_{20.0};
    double longitud_perno_mm_{350.0};
    connections::TipoTerminacionPerno tipo_perno_{connections::TipoTerminacionPerno::Patilla90Grados};
    double espesor_rig_edicion_mm_{10.0};
    double altura_rig_edicion_mm_{120.0};
    std::string diagnostico_en_vivo_;
};

/**
 * @brief Categoría y formato unificado de exportación a disco en
 * `DialogoExportacionFichero` (`ActiveModalDialog::ExportacionFichero`).
 */
enum class CategoriaExportacionFichero : std::uint8_t {
    Listados = 0,       ///< Listados de obra (`PDF`, `DOCX`, `RTF`, `HTML`, `TXT`, `CSV`)
    Planos = 1,         ///< Planos 2D/3D (`DXF`, `SVG/DWG`, `PDF`)
    ModeloBim = 2       ///< Modelos BIM y Fabricación (`IFC2x3`, `IFC4`, `glTF 2.0`, `CIS/2`, `Tekla`, `TecnoMETAL`)
};

enum class FormatoExportacionUnificado : std::uint8_t {
    // Listados
    Listado_PDF = 0,
    Listado_DOCX = 1,
    Listado_RTF = 2,
    Listado_HTML = 3,
    Listado_TXT = 4,
    Listado_CSV = 5,
    // Planos
    Plano_DXF = 6,
    Plano_SVG_DWG = 7,
    Plano_PDF = 8,
    // BIM y Fabricación
    BIM_IFC2x3 = 9,
    BIM_IFC4 = 10,
    BIM_GLTF2 = 11,
    BIM_CIS2 = 12,
    BIM_Tekla = 13,
    BIM_TecnoMETAL = 14
};

/**
 * @brief Diálogo modal interactivo con selector nativo `GetSaveFileNameW`
 * ("Guardar como...") para exportar Listados, Planos y Modelos BIM a disco real
 * (`ActiveModalDialog::ExportacionFichero`).
 */
class DialogoExportacionFichero {
public:
    static constexpr int kWidthPx  = 720;
    static constexpr int kHeightPx = 460;

    void configure_for_category(CategoriaExportacionFichero cat,
                                std::string_view default_project_name = "ObraCypeClon");

    CategoriaExportacionFichero categoria() const noexcept { return categoria_; }
    void set_categoria(CategoriaExportacionFichero cat);

    FormatoExportacionUnificado formato() const noexcept { return formato_; }
    void set_formato(FormatoExportacionUnificado fmt);

    const std::string& ruta_fichero_salida() const noexcept { return ruta_fichero_salida_; }
    void set_ruta_fichero_salida(std::string ruta);

    io::FormatoHojaPlano tamano_hoja_plano() const noexcept { return tamano_hoja_plano_; }
    void set_tamano_hoja_plano(io::FormatoHojaPlano t) noexcept { tamano_hoja_plano_ = t; }

    double escala_plano() const noexcept { return escala_plano_; }
    void set_escala_plano(double esc) noexcept {
        if (esc > 1.0) escala_plano_ = esc;
    }

    static std::string_view nombre_categoria(CategoriaExportacionFichero cat) noexcept;
    static std::string_view nombre_formato(FormatoExportacionUnificado fmt) noexcept;
    static std::string_view extension_por_defecto(FormatoExportacionUnificado fmt) noexcept;

    /**
     * @brief Genera el documento/modelo de salida y lo escribe físicamente en
     * `ruta_fichero_salida_` (creando directorios padre si es necesario).
     */
    bool export_to_disk(const model::Obra& obra,
                        const solver::SolverSummary& solver_results,
                        const codes::ResumenComprobacionObra& design_summary,
                        const std::vector<connections::UnionEstructural3d>& connections,
                        const std::vector<connections::PlacaAnclaje3d>& baseplates,
                        const foundation::ModeloCompletoCimentacion& foundation_model,
                        io::DocumentoListadoObra& out_report_doc,
                        std::string& out_payload,
                        std::size_t& out_bytes_written);

    const std::string& ultimo_mensaje_estado() const noexcept { return ultimo_mensaje_estado_; }
    std::size_t ultimos_bytes_escritos() const noexcept { return ultimos_bytes_escritos_; }

private:
    void sync_default_extension_in_path();

    CategoriaExportacionFichero categoria_{CategoriaExportacionFichero::Listados};
    FormatoExportacionUnificado formato_{FormatoExportacionUnificado::Listado_PDF};
    std::string ruta_fichero_salida_{"ObraCypeClon_Listado.pdf"};
    io::FormatoHojaPlano tamano_hoja_plano_{io::FormatoHojaPlano::ISO_A1};
    double escala_plano_{50.0};
    std::string ultimo_mensaje_estado_;
    std::size_t ultimos_bytes_escritos_{0};
};

// ============================================================================
// FASE 15 (A-040 / P-16.1 / T-025): Diálogos Modales Interactivos de los
// Editores Avanzados de Pilares H.A. (`pilares_armaduras`), Pórticos de Vigas
// H.A. (`pv_ed_editar_todos_portico`) y Uniones Metálicas (`ued_editar`)
// ============================================================================

/**
 * @brief Diálogo modal interactivo del Editor Avanzado de Pilares de Hormigón Armado
 * (`pilares.dll`, `pilararm.dll`, `visesfpil.dll`, `comphorm.dll` — comando `pilares_armaduras` /
 * `ActiveModalDialog::EditorPilarHormigon`).
 *
 * Incluye:
 * - Visualización de las curvas del diagrama de interacción última $N-M_y$ y $N-M_z$ y puntos del
 *   contorno de Bresler ($(\mu_y)^\alpha + (\mu_z)^\alpha \le 1.0$) con amplificación de 2.º orden $e_2$.
 * - Edición interactiva de sección ($b_x \times b_y$ o diámetro $D$), armaduras longitudinales
 *   (esquinas y caras $X, Y$) y transversales (diámetro de estribo, ramas y separación central/crítica).
 * - Bloqueo / desbloqueo de armadura (`bloqueado_armado`) y recálculo/dimensionamiento en vivo con
 *   `ReinforcedConcreteEditorEngine`.
 */
class DialogoEditorPilarHormigon {
public:
    static constexpr int kWidthPx  = 860;
    static constexpr int kHeightPx = 600;

    void load_from_obra(model::Obra& obra,
                        const solver::SolverSummary& solver_results,
                        std::uint32_t pilar_id = 0,
                        std::size_t tramo_index = 0);

    std::size_t pilar_index() const noexcept { return pilar_idx_; }
    void select_pilar_index(model::Obra& obra,
                            const solver::SolverSummary& solver_results,
                            std::size_t idx);

    std::size_t tramo_index() const noexcept { return tramo_idx_; }
    void select_tramo_index(const model::Obra& obra,
                            const solver::SolverSummary& solver_results,
                            std::size_t idx);

    model::PilarEstructural& pilar_draft_mut() noexcept { return pilar_draft_; }
    const model::PilarEstructural& pilar_draft() const noexcept { return pilar_draft_; }

    model::TramoPilarPlanta& tramo_activo_mut() noexcept;
    const model::TramoPilarPlanta& tramo_activo() const noexcept;

    model::ArmadoTramoPilar& armado_activo_mut() noexcept { return tramo_activo_mut().armado; }
    const model::ArmadoTramoPilar& armado_activo() const noexcept { return tramo_activo().armado; }

    const codes::ResumenEditorTramoPilar& resumen_tramo() const noexcept { return resumen_tramo_; }

    // Setters geométricos y de armado con recálculo opcional
    void set_dimensiones_seccion_m(double ancho_x_m, double ancho_y_m) noexcept;
    void set_armado_esquinas(std::uint32_t num_barras, std::uint32_t diametro_mm) noexcept;
    void set_armado_caras(std::uint32_t num_cara_x, std::uint32_t diam_cara_x_mm,
                          std::uint32_t num_cara_y, std::uint32_t diam_cara_y_mm) noexcept;
    void set_estribos(std::uint32_t diametro_mm, double sep_central_cm,
                      double sep_critica_cm = 10.0,
                      std::uint32_t num_ramas_x = 2,
                      std::uint32_t num_ramas_y = 2) noexcept;
    void set_bloqueado_armado(bool bloq) noexcept { pilar_draft_.bloqueado_armado = bloq; }
    bool bloqueado_armado() const noexcept { return pilar_draft_.bloqueado_armado; }

    // Punto del contorno de Bresler (My_Rd(theta), Mz_Rd(theta)) para el axil de la combinación pésima
    struct PuntoContornoBresler2d {
        double angulo_rad{0.0};
        double my_rd_knm{0.0};
        double mz_rd_knm{0.0};
    };
    const std::vector<PuntoContornoBresler2d>& contorno_bresler_activo() const noexcept {
        return contorno_bresler_;
    }

    // Recálculo y dimensionamiento en vivo con ReinforcedConcreteEditorEngine
    bool recalcular_en_vivo(const model::Obra& obra,
                            const solver::SolverSummary& solver_results);
    bool dimensionar_en_vivo(model::Obra& obra,
                             const solver::SolverSummary& solver_results,
                             bool redimensionar_geometria = false);

    // Aplica los cambios al pilar en la obra
    bool apply_to_obra(model::Obra& obra,
                       const solver::SolverSummary& solver_results);

    const std::string& diagnostico_en_vivo() const noexcept { return diagnostico_en_vivo_; }

private:
    void ensure_default_pilar_exists(model::Obra& obra);
    void rebuild_bresler_contour() noexcept;
    void sync_diagnostico();

    std::size_t pilar_idx_{0};
    std::size_t tramo_idx_{0};
    model::PilarEstructural pilar_draft_{};
    codes::ResumenEditorTramoPilar resumen_tramo_{};
    std::vector<PuntoContornoBresler2d> contorno_bresler_;
    std::string diagnostico_en_vivo_;
};

/**
 * @brief Diálogo modal interactivo del Editor Avanzado de Vigas / Pórticos de Hormigón Armado
 * (`porvigas.dll`, `seccviga.dll`, `comphorm.dll` — comando `pv_ed_editar_todos_portico` /
 * `ActiveModalDialog::EditorVigaPorticoHormigon`).
 *
 * Incluye:
 * - Visualización de la gráfica longitudinal de área de armadura necesaria $A_{s,\text{nec}}(x)$
 *   vs. efectivamente dispuesta $A_{s,\text{disp}}(x)$ (superior e inferior con decalaje y anclajes).
 * - Edición interactiva de sección ($b \times h$), barras de montaje corridas, refuerzos negativos
 *   (apoyo izq/der), refuerzos positivos en vano, armadura de piel y estribos.
 * - Comprobación en vivo de abertura característica de fisura $w_k$ y flecha activa diferida por
 *   inercia fisurada equivalente de Branson $I_{ef}$.
 */
class DialogoEditorVigaPorticoHormigon {
public:
    static constexpr int kWidthPx  = 880;
    static constexpr int kHeightPx = 610;

    void load_from_obra(model::Obra& obra,
                        const solver::SolverSummary& solver_results,
                        std::uint32_t portico_id = 0,
                        std::size_t vano_index = 0);

    std::size_t portico_index() const noexcept { return portico_idx_; }
    void select_portico_index(model::Obra& obra,
                              const solver::SolverSummary& solver_results,
                              std::size_t idx);

    std::size_t vano_index() const noexcept { return vano_idx_; }
    void select_vano_index(const model::Obra& obra,
                           const solver::SolverSummary& solver_results,
                           std::size_t idx);

    model::PorticoVigasEstructural& portico_draft_mut() noexcept { return portico_draft_; }
    const model::PorticoVigasEstructural& portico_draft() const noexcept { return portico_draft_; }

    model::VanoVigaHormigon& vano_activo_mut() noexcept;
    const model::VanoVigaHormigon& vano_activo() const noexcept;

    model::ArmadoVanoViga& armado_activo_mut() noexcept { return vano_activo_mut().armado; }
    const model::ArmadoVanoViga& armado_activo() const noexcept { return vano_activo().armado; }

    const codes::ResumenEditorVanoViga& resumen_vano() const noexcept { return resumen_vano_; }

    // Setters geométricos y de armado
    void set_dimensiones_seccion_m(double ancho_b_m, double canto_h_m) noexcept;
    void set_armadura_montaje(std::uint32_t n_sup, std::uint32_t diam_sup_mm,
                              std::uint32_t n_inf, std::uint32_t diam_inf_mm) noexcept;
    void set_refuerzos_negativos(std::uint32_t n_izq, std::uint32_t diam_izq_mm, double long_izq_m,
                                 std::uint32_t n_der, std::uint32_t diam_der_mm, double long_der_m) noexcept;
    void set_refuerzo_positivo_vano(std::uint32_t n_vano, std::uint32_t diam_vano_mm) noexcept;
    void set_armadura_piel(std::uint32_t n_por_cara, std::uint32_t diam_piel_mm) noexcept;
    void set_estribos(std::uint32_t diam_mm, std::uint32_t num_ramas,
                      double sep_extremos_cm, double sep_central_cm) noexcept;
    void set_bloqueado_armado(bool bloq) noexcept { portico_draft_.bloqueado_armado = bloq; }
    bool bloqueado_armado() const noexcept { return portico_draft_.bloqueado_armado; }

    // Recálculo y dimensionamiento en vivo con ReinforcedConcreteEditorEngine
    bool recalcular_en_vivo(const model::Obra& obra,
                            const solver::SolverSummary& solver_results);
    bool dimensionar_en_vivo(model::Obra& obra,
                             const solver::SolverSummary& solver_results);

    // Aplica los cambios al pórtico de vigas en la obra
    bool apply_to_obra(model::Obra& obra,
                       const solver::SolverSummary& solver_results);

    const std::string& diagnostico_en_vivo() const noexcept { return diagnostico_en_vivo_; }

private:
    void ensure_default_portico_exists(model::Obra& obra);
    void sync_diagnostico();

    std::size_t portico_idx_{0};
    std::size_t vano_idx_{0};
    model::PorticoVigasEstructural portico_draft_{};
    codes::ResumenEditorVanoViga resumen_vano_{};
    std::string diagnostico_en_vivo_;
};

/**
 * @brief Diálogo modal interactivo del Editor de Uniones Soldadas y Atornilladas
 * (`uniones.dll`, `unionbase.dll`, `unionbase2.dll`, `bimjsunion.dll` — comando `ued_editar` /
 * `ActiveModalDialog::EditorUnionMetalica`).
 *
 * Incluye:
 * - Edición interactiva de tipología (soldada / atornillada con chapa frontal), dimensiones y espesor
 *   de chapa frontal, rigidizadores y cartela inferior.
 * - Configuración de tornillería: filas, columnas, paso vertical/horizontal, diámetro métrico
 *   (`M12`..`M36`), clase de acero (`8.8` / `10.9`) y pretensado.
 * - Configuración de gargantas efectivas de soldadura ($a_f, a_w$ en mm).
 * - Visualización de la curva Momento-Rotación ($M-\phi$, rigidez inicial $S_{j,\text{ini}}$, rigidez
 *   secante $S_j$, momento resistente $M_{j,Rd}$) y despiece 3D con `ConnectionsEngine`.
 */
class DialogoEditorUnionMetalica {
public:
    static constexpr int kWidthPx  = 860;
    static constexpr int kHeightPx = 590;

    void load_from_connections(const model::Obra& obra,
                               const solver::SolverSummary& solver_results,
                               std::vector<connections::UnionEstructural3d>& connections,
                               std::uint32_t nudo_o_union_id = 0);

    std::size_t union_index() const noexcept { return union_idx_; }
    void select_union_index(const model::Obra& obra,
                            const solver::SolverSummary& solver_results,
                            const std::vector<connections::UnionEstructural3d>& connections,
                            std::size_t idx);

    connections::UnionEstructural3d& union_mut() noexcept { return union_draft_; }
    const connections::UnionEstructural3d& union_actual() const noexcept { return union_draft_; }

    // Setters interactivos de chapa frontal, rigidizadores, tornillos y soldadura
    void set_es_atornillada(bool atornillada) noexcept;
    void set_chapa_frontal_mm(double ancho_mm, double alto_mm, double espesor_mm) noexcept;
    void set_cartela_inferior(bool activa, double longitud_mm = 350.0, double canto_mm = 200.0) noexcept;
    void set_tornilleria(std::string_view diametro_designacion,
                         connections::ClaseAceroTornillo clase,
                         std::uint32_t num_filas,
                         std::uint32_t num_columnas,
                         bool pretensados = false,
                         double paso_v_mm = 90.0,
                         double paso_h_mm = 100.0) noexcept;
    void set_garganta_soldadura_mm(double garganta_a_mm) noexcept;
    void set_bloqueada(bool bloq) noexcept { union_draft_.bloqueada = bloq; }
    bool bloqueada() const noexcept { return union_draft_.bloqueada; }

    // Getters de edición rápida
    double chapa_ancho_mm() const noexcept;
    double chapa_alto_mm() const noexcept;
    double chapa_espesor_mm() const noexcept;
    std::string diametro_tornillo() const noexcept;
    connections::ClaseAceroTornillo clase_tornillo() const noexcept;
    std::uint32_t filas_tornillos() const noexcept;
    std::uint32_t columnas_tornillos() const noexcept;
    bool tornillos_pretensados() const noexcept;
    double garganta_soldadura_mm() const noexcept;
    const connections::AnalisisRigidezRotacionalUnion& rigidez_rotacional_activa() const noexcept;

    static const std::vector<std::string>& diametros_tornillos_disponibles();

    // Comprobación, dimensionamiento y aplicación de rigidez rotacional en vivo con ConnectionsEngine
    bool comprobar_en_vivo(const model::Obra& obra,
                           const solver::SolverSummary& solver_results);
    bool dimensionar_en_vivo(const model::Obra& obra,
                             const solver::SolverSummary& solver_results);

    // Guarda la unión editada en la lista de uniones y opcionalmente transfiere Sj a la obra
    bool apply_to_connections(model::Obra& obra,
                              std::vector<connections::UnionEstructural3d>& connections,
                              bool aplicar_rigidez_rotacional_a_obra = true) const;

    const std::string& diagnostico_en_vivo() const noexcept { return diagnostico_en_vivo_; }

private:
    void ensure_subelements_initialized() noexcept;
    void sync_diagnostico();

    std::size_t union_idx_{0};
    connections::UnionEstructural3d union_draft_{};
    connections::AnalisisRigidezRotacionalUnion fallback_rigidez_{};
    std::string diagnostico_en_vivo_;
};

// ============================================================================
// FASE 15 (A-041 / P-16.2 / T-026): Diálogo Modal de Gestión de Archivos `.ed3`
// (`Archivo_GestionArchivos`, `Archivo_Guardar`, `Archivo_GuardarComo`)
// ============================================================================

class DialogoGestionArchivosEd3 {
public:
    static constexpr int kWidthPx  = 700;
    static constexpr int kHeightPx = 460;

    void sync_from_obra_and_welcome(const model::Obra& obra,
                                    const WelcomeScreenModel& welcome);

    const std::string& ruta_fichero_ed3() const noexcept { return ruta_fichero_ed3_; }
    void set_ruta_fichero_ed3(std::string path);

    const std::string& descripcion_obra() const noexcept { return descripcion_obra_; }
    void set_descripcion_obra(std::string desc) { descripcion_obra_ = std::move(desc); }

    std::size_t selected_recent_index() const noexcept { return selected_recent_idx_; }
    void set_selected_recent_index(const WelcomeScreenModel& welcome, std::size_t idx);

    bool save_project_to_disk(model::Obra& obra, WelcomeScreenModel& welcome);
    bool load_project_from_disk(model::Obra& obra, WelcomeScreenModel& welcome);

    const std::string& ultimo_mensaje_estado() const noexcept { return ultimo_mensaje_estado_; }

private:
    std::string ruta_fichero_ed3_{"Obra1.ed3"};
    std::string descripcion_obra_{"Obra de CYPE 3D"};
    std::size_t selected_recent_idx_{0};
    std::string ultimo_mensaje_estado_;
};

// ============================================================================
// FASE 16 (A-043, A-044, A-045): Diálogos Modales de Rejilla 3D, Curva de Capacidad
// Pushover N2, Resistencia al Fuego y Opciones/Tablas de Armado de Cimentación
// ============================================================================

/**
 * @brief Diálogo modal de edición de la Rejilla 3D de Trabajo (`Planos_Rejilla` /
 * `ActiveModalDialog::RejillaTrabajo` — Fase 16 / A-043).
 */
class DialogoRejillaTrabajo {
public:
    static constexpr int kWidthPx  = 620;
    static constexpr int kHeightPx = 420;

    void load_from_obra(const model::Obra& obra);
    bool apply_to_obra(model::Obra& obra) const;

    const std::string& nombre() const noexcept { return nombre_; }
    void set_nombre(std::string n) { nombre_ = std::move(n); }

    const core::Vec3d& origen_m() const noexcept { return origen_m_; }
    void set_origen_m(const core::Vec3d& o) noexcept { origen_m_ = o; }

    double paso_x_m() const noexcept { return paso_x_m_; }
    double paso_y_m() const noexcept { return paso_y_m_; }
    void set_pasos_m(double px, double py) noexcept;

    std::uint32_t num_lineas_x() const noexcept { return num_lineas_x_; }
    std::uint32_t num_lineas_y() const noexcept { return num_lineas_y_; }
    void set_num_lineas(std::uint32_t nx, std::uint32_t ny) noexcept;

    bool visible() const noexcept { return visible_; }
    void set_visible(bool v) noexcept { visible_ = v; }

    std::vector<double> build_coords_x() const;
    std::vector<double> build_coords_y() const;
    std::string resumen_lineas() const;

private:
    std::string nombre_{"Rejilla general"};
    core::Vec3d origen_m_{0.0, 0.0, 0.0};
    double paso_x_m_{5.0};
    double paso_y_m_{5.0};
    std::uint32_t num_lineas_x_{5};
    std::uint32_t num_lineas_y_{5};
    bool visible_{true};
};

/**
 * @brief Diálogo modal interactivo de Análisis Pushover N2, Curva de Capacidad,
 * Bilinealización, Espectro ADRS y Estado de Rótulas Plásticas (`PO_curva_capacidad`,
 * `PO_comp_rotulas`, `PO_Combinaciones` / `ActiveModalDialog::PushoverCapacidad` — Fase 16 / A-044).
 */
class DialogoPushoverCapacidad {
public:
    static constexpr int kWidthPx  = 860;
    static constexpr int kHeightPx = 580;

    void sync_and_calculate(const model::Obra& obra, solver::SolverSummary& solver_results);

    std::uint32_t nudo_control_id() const noexcept { return nudo_control_id_; }
    void set_nudo_control_id(std::uint32_t nid) noexcept { nudo_control_id_ = nid; }

    const core::Vec3d& direccion_empuje() const noexcept { return direccion_empuje_; }
    void set_direccion_empuje(const core::Vec3d& dir) noexcept { direccion_empuje_ = dir; }

    std::uint32_t num_pasos() const noexcept { return num_pasos_; }
    void set_num_pasos(std::uint32_t n) noexcept;

    double desplazamiento_objetivo_max_m() const noexcept { return desp_objetivo_max_m_; }
    void set_desplazamiento_objetivo_max_m(double d_m) noexcept;

    const solver::PushoverAnalysisResult& resultado() const noexcept { return resultado_; }
    const std::string& diagnostico_en_vivo() const noexcept { return diagnostico_en_vivo_; }

private:
    void sync_diagnostico();

    std::uint32_t nudo_control_id_{0};
    core::Vec3d direccion_empuje_{1.0, 0.0, 0.0};
    std::uint32_t num_pasos_{25};
    double desp_objetivo_max_m_{0.20};
    solver::PushoverAnalysisResult resultado_{};
    std::string diagnostico_en_vivo_;
};

/**
 * @brief Diálogo modal de configuración de Comprobación de Resistencia al Fuego
 * (`Resistencia_Fuego_Datos_Comprobacion`, `Exposicion_Caras`, `Espesor_Revestimiento`,
 * `Grupos` / `ActiveModalDialog::ResistenciaFuego` — Fase 16 / A-044).
 */
class DialogoResistenciaFuego {
public:
    static constexpr int kWidthPx  = 640;
    static constexpr int kHeightPx = 440;

    void load_from_obra(const model::Obra& obra, std::uint32_t barra_id = 0);
    bool apply_to_obra(model::Obra& obra) const;

    bool comprobar_fuego_activo() const noexcept { return activo_; }
    void set_comprobar_fuego_activo(bool a) noexcept { activo_ = a; }

    const std::string& clase_resistencia() const noexcept { return clase_resistencia_; }
    void set_clase_resistencia(std::string c) { clase_resistencia_ = std::move(c); }

    const std::string& tipo_revestimiento() const noexcept { return tipo_revestimiento_; }
    void set_tipo_revestimiento(std::string r) { tipo_revestimiento_ = std::move(r); }

    std::uint32_t caras_expuestas() const noexcept { return caras_expuestas_; }
    void set_caras_expuestas(std::uint32_t caras) noexcept;

    double espesor_revestimiento_mm() const noexcept { return espesor_revestimiento_mm_; }
    void set_espesor_revestimiento_mm(double e_mm) noexcept;

    double temperatura_critica_c() const noexcept { return temperatura_critica_c_; }
    void set_temperatura_critica_c(double t_c) noexcept;

    std::uint32_t target_barra_id() const noexcept { return target_barra_id_; }
    bool aplicar_a_toda_la_obra() const noexcept { return aplicar_a_toda_la_obra_; }
    void set_aplicar_a_toda_la_obra(bool all) noexcept { aplicar_a_toda_la_obra_ = all; }

    static const std::vector<std::string>& clases_resistencia_disponibles();
    static const std::vector<std::string>& revestimientos_disponibles();

private:
    std::uint32_t target_barra_id_{0};
    bool aplicar_a_toda_la_obra_{true};
    bool activo_{true};
    std::string clase_resistencia_{"R 60"};
    std::string tipo_revestimiento_{"Pintura intumescente"};
    std::uint32_t caras_expuestas_{4};
    double espesor_revestimiento_mm_{1.5};
    double temperatura_critica_c_{550.0};
};

/**
 * @brief Diálogo modal de Opciones de Cálculo y Tablas de Armado de Cimentación
 * (`opciones_recubrimientos`, `opciones_mermas`, `opciones_hormigon_limpieza`,
 * `opciones_elemento_aislado`, `opciones_encepados`, `opciones_vigas_*`, `tablas_armado_*` /
 * `ActiveModalDialog::OpcionesCimentacion` — Fase 16 / A-045).
 */
class DialogoOpcionesCimentacion {
public:
    static constexpr int kWidthPx  = 780;
    static constexpr int kHeightPx = 540;

    void load_from_model(const model::Obra& obra,
                         const foundation::ModeloCompletoCimentacion& model);
    bool apply_to_model(model::Obra& obra,
                        foundation::ModeloCompletoCimentacion& model) const;

    foundation::OpcionesCalculoCimentacion& opciones_mut() noexcept { return opciones_; }
    const foundation::OpcionesCalculoCimentacion& opciones() const noexcept { return opciones_; }

    double tension_persistente_mpa() const noexcept { return tension_persistente_mpa_; }
    double tension_accidental_mpa() const noexcept { return tension_accidental_mpa_; }
    void set_tensiones_terreno_mpa(double pers_mpa, double acc_mpa) noexcept;

    const std::vector<foundation::EntradaTablaArmadoZapata>& tabla_zapatas() const noexcept {
        return tabla_zapatas_;
    }
    const std::vector<foundation::EntradaTablaVigaCimentacion>& tabla_vigas() const noexcept {
        return tabla_vigas_;
    }
    const std::vector<foundation::EntradaCatalogoPilote>& tabla_pilotes() const noexcept {
        return tabla_pilotes_;
    }

    std::size_t active_tab_index() const noexcept { return active_tab_idx_; }
    void set_active_tab_index(std::size_t idx) noexcept { active_tab_idx_ = idx % 3; }

private:
    foundation::OpcionesCalculoCimentacion opciones_{};
    double tension_persistente_mpa_{0.20};
    double tension_accidental_mpa_{0.30};
    std::size_t active_tab_idx_{0}; // 0: Opciones Generales, 1: Tablas Armado Zapatas, 2: Tablas Vigas y Pilotes
    std::vector<foundation::EntradaTablaArmadoZapata> tabla_zapatas_;
    std::vector<foundation::EntradaTablaVigaCimentacion> tabla_vigas_;
    std::vector<foundation::EntradaCatalogoPilote> tabla_pilotes_;
};

// ============================================================================
// FASE 17 (A-047 y A-048): Diálogos Modales Interactivos de Propiedades de
// Láminas MEF (`DialogoPropiedadesLaminaMef`), Gestión de Biblioteca de Perfiles
// y Catálogos de Fabricante (`DialogoBibliotecaPerfiles`) y Gestión de Capas y
// Referencias en Lienzo 3D (`DialogoGestionCapasReferencias`)
// ============================================================================

/**
 * @brief Diálogo modal interactivo de propiedades de Láminas MEF (`lamef_desc_seccion`,
 * `lamef_material`, `lamef_enrase`, `lamef_edfrig`, `lamef_discretizacion`,
 * `lamef_vinc_ext_aristas`, `lamef_vinc_int_aristas`, `lamef_bandas_integracion` /
 * `ActiveModalDialog::PropiedadesLaminaMef` — Fase 17 / A-047).
 */
class DialogoPropiedadesLaminaMef {
public:
    static constexpr int kWidthPx  = 780;
    static constexpr int kHeightPx = 560;

    void load_from_lamina(const model::Obra& obra,
                          std::uint32_t lamina_id,
                          std::vector<std::uint32_t> target_ids = {});
    bool apply_to_obra(model::Obra& obra,
                       double& out_active_thickness_m,
                       std::string& out_active_material) const;

    const std::vector<std::uint32_t>& target_lamina_ids() const noexcept { return target_lamina_ids_; }
    void set_target_lamina_ids(std::vector<std::uint32_t> ids) { target_lamina_ids_ = std::move(ids); }

    double espesor_m() const noexcept { return espesor_m_; }
    void set_espesor_m(double e_m) noexcept;
    double espesor_mm() const noexcept { return espesor_m_ * 1000.0; }
    void set_espesor_mm(double e_mm) noexcept { set_espesor_m(e_mm * 0.001); }

    model::FamiliaMaterialLamina familia_material() const noexcept { return familia_; }
    void set_familia_material(model::FamiliaMaterialLamina fam) noexcept;
    model::FamiliaMaterialLamina familia() const noexcept { return familia_; }
    void set_familia(model::FamiliaMaterialLamina fam) noexcept { set_familia_material(fam); }

    const std::string& material() const noexcept { return material_; }
    void set_material(std::string mat);

    double modulo_elasticidad_mpa() const noexcept { return modulo_elasticidad_mpa_; }
    void set_modulo_elasticidad_mpa(double e_mpa) noexcept;

    double coef_poisson() const noexcept { return coef_poisson_; }
    void set_coef_poisson(double nu) noexcept;
    double coeficiente_poisson() const noexcept { return coef_poisson_; }
    void set_coeficiente_poisson(double nu) noexcept { set_coef_poisson(nu); }

    double peso_especifico_kn_m3() const noexcept { return peso_especifico_kn_m3_; }
    void set_peso_especifico_kn_m3(double gamma_kn_m3) noexcept;

    bool incluir_peso_propio() const noexcept { return incluir_peso_propio_; }
    void set_incluir_peso_propio(bool inc) noexcept { incluir_peso_propio_ = inc; }

    model::EnraseLamina enrase() const noexcept { return enrase_; }
    void set_enrase(model::EnraseLamina enr) noexcept { enrase_ = enrase_; enrase_ = enr; }

    double desfase_z_m() const noexcept { return desfase_z_m_; }
    void set_desfase_z_m(double dz_m) noexcept { desfase_z_m_ = dz_m; }
    double desfase_z_mm() const noexcept { return desfase_z_m_ * 1000.0; }
    void set_desfase_z_mm(double dz_mm) noexcept { desfase_z_m_ = dz_mm * 0.001; }

    double angulo_giro_ejes_deg() const noexcept { return angulo_giro_ejes_deg_; }
    void set_angulo_giro_ejes_deg(double deg) noexcept { angulo_giro_ejes_deg_ = deg; }
    double angulo_ejes_locales_deg() const noexcept { return angulo_giro_ejes_deg_; }
    void set_angulo_ejes_locales_deg(double deg) noexcept { angulo_giro_ejes_deg_ = deg; }

    bool invertir_eje_z() const noexcept { return invertir_eje_z_; }
    void set_invertir_eje_z(bool inv) noexcept { invertir_eje_z_ = inv; }

    double tamano_discretizacion_m() const noexcept { return tamano_discretizacion_m_; }
    void set_tamano_discretizacion_m(double h_m) noexcept;
    double tamano_max_triangulo_m() const noexcept { return tamano_discretizacion_m_; }
    void set_tamano_max_triangulo_m(double h_m) noexcept { set_tamano_discretizacion_m(h_m); }

    model::FactoresRigidezLamina& factores_rigidez_mut() noexcept { return factores_rigidez_; }
    const model::FactoresRigidezLamina& factores_rigidez() const noexcept { return factores_rigidez_; }
    void set_factores_rigidez_simplificados(double f_axil, double f_flex, double f_cort) noexcept;

    // Vinculación exterior/interior de arista seleccionada (`lamef_vinc_ext_aristas`, `lamef_vinc_int_aristas`)
    std::uint32_t arista_activa_index() const noexcept { return arista_activa_idx_; }
    void set_arista_activa_index(std::uint32_t idx) noexcept { arista_activa_idx_ = idx; }

    model::TipoVinculacionInteriorArista vinc_interior_arista() const noexcept { return vinc_int_arista_; }
    void set_vinc_interior_arista(model::TipoVinculacionInteriorArista v) noexcept { vinc_int_arista_ = v; }
    void set_vinculacion_interior_arista(std::uint32_t idx, model::TipoVinculacionInterior v) noexcept {
        arista_activa_idx_ = idx;
        if (v == model::TipoVinculacionInterior::Articulado) {
            vinc_int_arista_ = model::TipoVinculacionInteriorArista::Articulada;
        } else {
            vinc_int_arista_ = model::TipoVinculacionInteriorArista::Empotrada;
        }
    }

    model::VinculacionExterior vinc_exterior_arista() const noexcept { return vinc_ext_arista_; }
    void set_vinc_exterior_arista(model::VinculacionExterior v) noexcept { vinc_ext_arista_ = v; }
    void set_vinculacion_exterior_arista(std::uint32_t idx, model::VinculacionExterior v) noexcept {
        arista_activa_idx_ = idx;
        vinc_ext_arista_ = v;
    }

    double rigidez_elastica_arista_kz_kn_m2() const noexcept { return rigidez_elastica_arista_kz_kn_m2_; }
    void set_rigidez_elastica_arista_kz_kn_m2(double kz) noexcept { rigidez_elastica_arista_kz_kn_m2_ = std::max(0.0, kz); }

    bool aplicar_vinc_a_todas_las_aristas() const noexcept { return aplicar_vinc_todas_aristas_; }
    void set_aplicar_vinc_a_todas_las_aristas(bool all) noexcept { aplicar_vinc_todas_aristas_ = all; }

    // Bandas de integración Wood-Armer (`lamef_bandas_integracion`)
    const std::vector<model::BandaIntegracionLamina>& bandas_integracion() const noexcept { return bandas_; }
    std::vector<model::BandaIntegracionLamina>& bandas_integracion_mut() noexcept { return bandas_; }
    void add_banda_integracion(std::string_view nombre,
                               const core::Vec3d& p_ini,
                               const core::Vec3d& p_fin,
                               double ancho_izq_m = 0.50,
                               double ancho_der_m = 0.50);
    void remove_ultima_banda_integracion() noexcept {
        if (!bandas_.empty()) bandas_.pop_back();
    }
    void clear_bandas_integracion() noexcept { bandas_.clear(); }

    const std::string& nueva_banda_nombre() const noexcept { return nueva_banda_nombre_; }
    void set_nueva_banda_nombre(std::string n) { nueva_banda_nombre_ = std::move(n); }
    double nueva_banda_ancho_izq_m() const noexcept { return nueva_banda_ancho_izq_m_; }
    void set_nueva_banda_ancho_izq_m(double w) noexcept { nueva_banda_ancho_izq_m_ = std::clamp(w, 0.05, 20.0); }
    double nueva_banda_ancho_der_m() const noexcept { return nueva_banda_ancho_der_m_; }
    void set_nueva_banda_ancho_der_m(double w) noexcept { nueva_banda_ancho_der_m_ = std::clamp(w, 0.05, 20.0); }

    static std::string_view nombre_familia(model::FamiliaMaterialLamina fam) noexcept;
    static std::string_view nombre_enrase(model::EnraseLamina enr) noexcept;
    static std::string_view nombre_vinc_int_arista(model::TipoVinculacionInteriorArista v) noexcept;
    static std::vector<std::string> materiales_disponibles(model::FamiliaMaterialLamina fam);
    std::vector<std::string> materiales_disponibles() const { return materiales_disponibles(familia_); }

    std::string resumen_diagnostico() const;
    std::string resumen_estado() const { return resumen_diagnostico(); }

private:
    std::vector<std::uint32_t> target_lamina_ids_;
    double espesor_m_{0.20};
    model::FamiliaMaterialLamina familia_{model::FamiliaMaterialLamina::Hormigon};
    std::string material_{"C25/30"};
    double modulo_elasticidad_mpa_{31000.0};
    double coef_poisson_{0.20};
    double peso_especifico_kn_m3_{25.0};
    bool incluir_peso_propio_{true};
    model::EnraseLamina enrase_{model::EnraseLamina::PlanoMedio};
    double desfase_z_m_{0.0};
    double angulo_giro_ejes_deg_{0.0};
    bool invertir_eje_z_{false};
    double tamano_discretizacion_m_{1.00};
    model::FactoresRigidezLamina factores_rigidez_{};

    std::uint32_t arista_activa_idx_{0};
    model::TipoVinculacionInteriorArista vinc_int_arista_{model::TipoVinculacionInteriorArista::Empotrada};
    model::VinculacionExterior vinc_ext_arista_{model::VinculacionExterior::Libre};
    double rigidez_elastica_arista_kz_kn_m2_{0.0};
    bool aplicar_vinc_todas_aristas_{false};

    std::vector<model::BandaIntegracionLamina> bandas_;
    std::string nueva_banda_nombre_{"Banda 1"};
    double nueva_banda_ancho_izq_m_{0.50};
    double nueva_banda_ancho_der_m_{0.50};
};

/**
 * @brief Entrada de catálogo comercial de fabricante de perfiles (`biblioteca_catalogos`).
 */
struct CatalogoFabricantePerfilesInfo {
    std::string id;
    std::string fabricante;
    std::string descripcion;
    model::FamiliaMaterialPerfil familia{model::FamiliaMaterialPerfil::AceroLaminado};
    std::vector<std::string> series_incluidas;
    bool instalado{true};
};

/**
 * @brief Diálogo modal interactivo de Gestión de Biblioteca de Perfiles y Catálogos
 * de Fabricante (`Gestion_biblioteca_perfiles`, `biblioteca_catalogos` /
 * `ActiveModalDialog::BibliotecaPerfiles` — Fase 17 / A-047).
 */
class DialogoBibliotecaPerfiles {
public:
    static constexpr int kWidthPx  = 840;
    static constexpr int kHeightPx = 560;

    DialogoBibliotecaPerfiles();

    void load_from_obra(const model::Obra& obra);

    model::FamiliaMaterialPerfil familia_activa() const noexcept { return familia_activa_; }
    model::FamiliaMaterialPerfil familia() const noexcept { return familia_activa_; }
    void seleccionar_familia(const model::Obra& obra, model::FamiliaMaterialPerfil fam);

    const std::string& serie_activa() const noexcept { return serie_activa_; }
    void seleccionar_serie(const model::Obra& obra, std::string_view serie_name);

    const std::string& perfil_seleccionado() const noexcept { return perfil_seleccionado_; }
    const std::string& perfil_activo() const noexcept { return perfil_seleccionado_; }
    void seleccionar_perfil(const model::Obra& obra, std::string_view perfil_ref);

    const model::ProfileSectionProperties& borrador_perfil() const noexcept { return draft_profile_; }
    model::ProfileSectionProperties& borrador_perfil_mut() noexcept { return draft_profile_; }
    const model::ProfileSectionProperties& perfil_borrador() const noexcept { return draft_profile_; }
    model::ProfileSectionProperties& perfil_borrador_mut() noexcept { return draft_profile_; }

    void set_borrador_referencia_y_serie(std::string ref, std::string serie);
    void set_borrador_dimensiones_mm(double h_mm, double b_mm, double tw_mm, double tf_mm, double r_mm = 8.0) noexcept;
    void recalcular_propiedades_borrador() noexcept;

    // Añade o actualiza el perfil borrador en ProfileLibraryManager de la obra
    bool registrar_perfil_en_obra(model::Obra& obra);

    // Importa un catálogo completo de fabricante (ArcelorMittal, Brausa, MetalPerf, Kingspan, Condesa, Egoin)
    std::size_t importar_catalogo_fabricante(model::Obra& obra, std::string_view fabricante_id);
    std::size_t importar_catalogo_fabricante(model::Obra& obra, std::size_t cat_idx) {
        if (cat_idx >= catalogos_fabricantes_.size()) return 0;
        return importar_catalogo_fabricante(obra, catalogos_fabricantes_[cat_idx].id);
    }

    const std::vector<CatalogoFabricantePerfilesInfo>& catalogos_fabricantes() const noexcept {
        return catalogos_fabricantes_;
    }
    std::size_t catalogo_fabricante_activo_index() const noexcept { return catalogo_fab_idx_; }
    void set_catalogo_fabricante_activo_index(std::size_t idx) noexcept;

    std::vector<std::string> series_disponibles(const model::Obra& obra) const;
    std::vector<std::string> list_series(const model::Obra& obra) const { return series_disponibles(obra); }
    std::vector<model::ProfileSectionProperties> perfiles_de_serie_activa(const model::Obra& obra) const;
    std::vector<std::string> list_perfiles(const model::Obra& obra) const {
        std::vector<std::string> out;
        for (const auto& p : perfiles_de_serie_activa(obra)) out.push_back(p.referencia);
        return out;
    }

    const std::string& ultimo_mensaje_estado() const noexcept { return ultimo_mensaje_; }
    const std::string& ultimo_mensaje() const noexcept { return ultimo_mensaje_; }

private:
    model::FamiliaMaterialPerfil familia_activa_{model::FamiliaMaterialPerfil::AceroLaminado};
    std::string serie_activa_{"IPE"};
    std::string perfil_seleccionado_{"IPE 200"};
    model::ProfileSectionProperties draft_profile_{};
    std::vector<CatalogoFabricantePerfilesInfo> catalogos_fabricantes_;
    std::size_t catalogo_fab_idx_{0};
    std::string ultimo_mensaje_;
};

/**
 * @brief Opciones de referencias y etiquetas visibles en el lienzo 3D (`Planos_Referencias`,
 * `Obra_opcs_numeracion`, `Obra_EtiquetasVigas` — Fase 17 / A-048).
 */
struct ConfiguracionReferenciasLienzo3d {
    bool mostrar_numeracion_nudos{true};
    bool mostrar_numeracion_barras{true};
    bool mostrar_perfil_barras{true};
    bool mostrar_longitud_barras{false};
    bool mostrar_etiquetas_pilares_vigas{true};
    bool mostrar_referencias_laminas_panyos{true};
    std::string prefijo_nudos{"N"};
    std::string prefijo_barras{"B"};
    std::string prefijo_pilares{"P"};
    std::string prefijo_vigas{"V-"};
};

/**
 * @brief Diálogo modal interactivo de Gestión de Capas y Referencias del Lienzo 3D
 * (`Planos_Referencias`, `Planos_MostrarOcultar`, `Obra_opcs_numeracion`, `Obra_EtiquetasVigas` /
 * `ActiveModalDialog::GestionCapasReferencias` — Fase 17 / A-048).
 */
class DialogoGestionCapasReferencias {
public:
    static constexpr int kWidthPx  = 780;
    static constexpr int kHeightPx = 540;

    void load_from_obra(const model::Obra& obra,
                        const DockingSystem& docking,
                        const ConfiguracionReferenciasLienzo3d& refs);
    bool apply_to_obra(model::Obra& obra,
                       DockingSystem& docking,
                       ConfiguracionReferenciasLienzo3d& out_refs) const;

    const std::vector<model::EtiquetaCapa>& capas() const noexcept { return capas_; }
    std::vector<model::EtiquetaCapa>& capas_mut() noexcept { return capas_; }

    std::size_t selected_capa_index() const noexcept { return selected_capa_idx_; }
    std::size_t selected_index() const noexcept { return selected_capa_idx_; }
    void set_selected_capa_index(std::size_t idx) noexcept;
    void set_selected_index(std::size_t idx) noexcept { set_selected_capa_index(idx); }

    std::uint32_t add_nueva_capa(std::string_view nombre,
                                 std::uint32_t color_rgb = 0x22C55E,
                                 bool visible = true,
                                 bool bloqueada = false);
    bool delete_capa_seleccionada();
    void toggle_capa_visible(std::size_t idx) noexcept;
    void toggle_capa_bloqueada(std::size_t idx) noexcept;
    void set_capa_color_rgb(std::size_t idx, std::uint32_t rgb) noexcept;
    void set_capa_nombre(std::size_t idx, std::string nombre);

    const std::string& nueva_capa_nombre() const noexcept { return nueva_capa_nombre_; }
    void set_nueva_capa_nombre(std::string n) { nueva_capa_nombre_ = std::move(n); }
    std::uint32_t nueva_capa_color_rgb() const noexcept { return nueva_capa_color_rgb_; }
    void set_nueva_capa_color_rgb(std::uint32_t rgb) noexcept { nueva_capa_color_rgb_ = rgb; }

    bool representar_usando_colores_capas() const noexcept { return representar_usando_colores_capas_; }
    void set_representar_usando_colores_capas(bool v) noexcept { representar_usando_colores_capas_ = v; }

    ConfiguracionReferenciasLienzo3d& referencias_mut() noexcept { return referencias_; }
    const ConfiguracionReferenciasLienzo3d& referencias() const noexcept { return referencias_; }

    std::string resumen_estado() const;

private:
    std::vector<model::EtiquetaCapa> capas_;
    std::size_t selected_capa_idx_{0};
    std::uint32_t capa_activa_id_{1};
    bool representar_usando_colores_capas_{false};
    std::string nueva_capa_nombre_{"Estructura Principal"};
    std::uint32_t nueva_capa_color_rgb_{0x0080FF};
    ConfiguracionReferenciasLienzo3d referencias_{};
};

// ============================================================================
// FASE 18 (A-049, A-050, A-051 / P-19.1, P-19.2, P-19.3 / T-034, T-035, T-036):
//   - A-049: Proyección 2D/3D de Etiquetas, Numeración y Referencias sobre el Lienzo OpenGL
//   - A-050: Diálogos Modales de Niveles/Plantas (`Planos_Niveles`, `pngrupla.dll`) y
//            Cuadros de Tirantes / Rótulas Plásticas (`Barra_Tirantes`, `PO_rotulas`, `PO_asignar_rotulas`)
//   - A-051: Diálogo Modal de Composición y Previsualización Gráfica de Planos de Obra
//            (`Archivo_Planos`, `enplanos.dll`, `cypeplan.dll`) y Mediciones (`Obra_Mediciones`)
// ============================================================================

/**
 * @brief Etiqueta 3D proyectada a coordenadas de pantalla 2D sobre el viewport OpenGL
 * (`Camera3d::project_to_screen` — Fase 18 / A-049).
 */
struct ProjectedViewportLabel2d {
    cad::EntityKind kind{cad::EntityKind::Nudo};
    std::uint32_t entity_id{0};
    core::Vec3d world_pos{0.0, 0.0, 0.0};
    int screen_x{0};
    int screen_y{0};
    double ndc_depth_z{0.0};
    std::string text;
    std::uint32_t color_rgb{0x1E3A8A};
};

/**
 * @brief Diálogo modal interactivo de Gestión de Niveles y Plantas Horizontales
 * (`Planos_Niveles`, `Obra_Plantas`, `Obra_niveles`, `pngrupla.dll` /
 * `ActiveModalDialog::NivelesPlantas` — Fase 18 / A-050).
 */
class DialogoNivelesPlantas {
public:
    static constexpr int kWidthPx  = 740;
    static constexpr int kHeightPx = 500;

    void load_from_obra(const model::Obra& obra);
    bool apply_to_obra(model::Obra& obra,
                       cad::MdiViewManager& mdi_manager,
                       bool create_2d_views = false) const;

    const std::vector<model::NivelPlanta>& niveles() const noexcept { return niveles_; }
    std::vector<model::NivelPlanta>& niveles_mut() noexcept { return niveles_; }

    std::size_t selected_index() const noexcept { return selected_idx_; }
    void set_selected_index(std::size_t idx) noexcept;

    std::uint32_t add_nivel(std::string_view nombre,
                            double cota_z_m,
                            double altura_entreplanta_m = 3.0,
                            std::uint32_t grupo_id = 1,
                            bool visible = true);
    bool edit_selected_nivel(std::string_view nombre,
                             double cota_z_m,
                             double altura_entreplanta_m,
                             std::uint32_t grupo_id,
                             bool visible);
    bool delete_selected_nivel();
    void toggle_nivel_visible(std::size_t idx) noexcept;

    // Generadores rápidos de vistas 2D de planta y rejilla asociada a un nivel
    std::uint32_t create_planta_2d_view_for_selected(cad::MdiViewManager& mdi_manager) const;
    std::size_t create_all_planta_2d_views(cad::MdiViewManager& mdi_manager) const;

    const std::string& edit_nombre() const noexcept { return edit_nombre_; }
    void set_edit_nombre(std::string n) { edit_nombre_ = std::move(n); }
    double edit_cota_z_m() const noexcept { return edit_cota_z_m_; }
    void set_edit_cota_z_m(double z) noexcept { edit_cota_z_m_ = z; }
    double edit_altura_m() const noexcept { return edit_altura_m_; }
    void set_edit_altura_m(double h) noexcept { edit_altura_m_ = std::max(0.10, h); }
    std::uint32_t edit_grupo_id() const noexcept { return edit_grupo_id_; }
    void set_edit_grupo_id(std::uint32_t g) noexcept { edit_grupo_id_ = std::max<std::uint32_t>(1, g); }
    bool generar_vistas_2d_al_aplicar() const noexcept { return generar_vistas_2d_al_aplicar_; }
    void set_generar_vistas_2d_al_aplicar(bool v) noexcept { generar_vistas_2d_al_aplicar_ = v; }

    std::string resumen_estado() const;

private:
    void sync_edit_fields_from_selection();

    std::vector<model::NivelPlanta> niveles_;
    std::size_t selected_idx_{0};
    std::string edit_nombre_{"Planta 1"};
    double edit_cota_z_m_{3.0};
    double edit_altura_m_{3.0};
    std::uint32_t edit_grupo_id_{1};
    bool generar_vistas_2d_al_aplicar_{true};
};

/**
 * @brief Diálogo modal interactivo de Cuadros de Arriostramiento de Tirantes en Cruz de San Andrés
 * y Definición/Asignación de Rótulas Plásticas FEMA 356 / ASCE 41
 * (`Barra_Tirantes`, `Barra_EmparejarArriostramientos`, `PO_rotulas`, `PO_asignar_rotulas`,
 * `Barra_rotulas_plasticas`, `Calculo_BibRotulasPlasticas` /
 * `ActiveModalDialog::CuadrosTirantesRotulas` — Fase 18 / A-050).
 */
class DialogoCuadrosTirantesRotulas {
public:
    static constexpr int kWidthPx  = 820;
    static constexpr int kHeightPx = 560;

    void load_from_obra(const model::Obra& obra,
                        std::vector<std::uint32_t> target_barra_ids = {},
                        std::size_t initial_tab = 0);
    bool apply_to_obra(model::Obra& obra);

    std::size_t active_tab_index() const noexcept { return active_tab_idx_; }
    void set_active_tab_index(std::size_t tab) noexcept { active_tab_idx_ = tab % 2; }

    const std::vector<std::uint32_t>& target_barra_ids() const noexcept { return target_barra_ids_; }
    void set_target_barra_ids(std::vector<std::uint32_t> ids) { target_barra_ids_ = std::move(ids); }

    // --- Pestaña 0: Cuadros de Arriostramiento de Tirantes (`Barra_Tirantes`) ---
    std::uint32_t barra_diagonal_1_id() const noexcept { return diag1_id_; }
    void set_barra_diagonal_1_id(std::uint32_t bid) noexcept { diag1_id_ = bid; }
    std::uint32_t barra_diagonal_2_id() const noexcept { return diag2_id_; }
    void set_barra_diagonal_2_id(std::uint32_t bid) noexcept { diag2_id_ = bid; }
    double tolerancia_coplanar_m() const noexcept { return tol_coplanar_m_; }
    void set_tolerancia_coplanar_m(double tol) noexcept { tol_coplanar_m_ = std::clamp(tol, 1e-4, 2.0); }

    model::CuadroArriostramientoTirantes validar_y_registrar_cuadro_tirantes(model::Obra& obra);
    std::size_t detectar_y_registrar_todos_los_cuadros_tirantes(model::Obra& obra);
    const model::CuadroArriostramientoTirantes& ultimo_cuadro_validado() const noexcept { return ultimo_cuadro_; }

    // --- Pestaña 1: Biblioteca y Asignación de Rótulas Plásticas (`PO_rotulas`, `PO_asignar_rotulas`) ---
    const std::vector<model::DefinicionRotulaPlastica>& catalogo_rotulas() const noexcept { return catalogo_rotulas_; }
    std::vector<model::DefinicionRotulaPlastica>& catalogo_rotulas_mut() noexcept { return catalogo_rotulas_; }

    std::size_t selected_rotula_index() const noexcept { return selected_rotula_idx_; }
    void set_selected_rotula_index(std::size_t idx) noexcept;
    const model::DefinicionRotulaPlastica& rotula_activa() const noexcept;
    model::DefinicionRotulaPlastica& rotula_activa_mut() noexcept;

    std::uint32_t add_definicion_rotula(
        std::string_view nombre,
        model::TipoRotulaPlastica tipo = model::TipoRotulaPlastica::FlexionEjeFuerteM3,
        double io_rad = 0.010,
        double ls_rad = 0.025,
        double cp_rad = 0.040,
        double endurecimiento = 0.03);

    bool asignar_en_extremo_inicial() const noexcept { return asignar_ini_; }
    void set_asignar_en_extremo_inicial(bool v) noexcept { asignar_ini_ = v; }
    bool asignar_en_extremo_final() const noexcept { return asignar_fin_; }
    void set_asignar_en_extremo_final(bool v) noexcept { asignar_fin_ = v; }
    double pos_relativa_ini() const noexcept { return pos_rel_ini_; }
    void set_pos_relativa_ini(double p) noexcept { pos_rel_ini_ = std::clamp(p, 0.0, 0.49); }
    double pos_relativa_fin() const noexcept { return pos_rel_fin_; }
    void set_pos_relativa_fin(double p) noexcept { pos_rel_fin_ = std::clamp(p, 0.51, 1.0); }

    std::size_t asignar_rotula_activa_a_barras_seleccionadas(model::Obra& obra);

    static std::string_view nombre_tipo_rotula(model::TipoRotulaPlastica t) noexcept;
    const std::string& ultimo_mensaje() const noexcept { return ultimo_mensaje_; }

private:
    std::size_t active_tab_idx_{0};
    std::vector<std::uint32_t> target_barra_ids_;

    // Tirantes
    std::uint32_t diag1_id_{1};
    std::uint32_t diag2_id_{2};
    double tol_coplanar_m_{0.05};
    model::CuadroArriostramientoTirantes ultimo_cuadro_{};

    // Rótulas plásticas FEMA 356
    std::vector<model::DefinicionRotulaPlastica> catalogo_rotulas_;
    std::size_t selected_rotula_idx_{0};
    bool asignar_ini_{true};
    bool asignar_fin_{true};
    double pos_rel_ini_{0.05};
    double pos_rel_fin_{0.95};
    std::string ultimo_mensaje_;
};

/**
 * @brief Diálogo modal interactivo de Composición y Previsualización Gráfica de Planos de Obra
 * y Mediciones Detalladas (`Archivo_Planos`, `Obra_Mediciones`, `enplanos.dll`, `cypeplan.dll` /
 * `ActiveModalDialog::CompositorPlanosObra` — Fase 18 / A-051).
 */
class DialogoCompositorPlanosObra {
public:
    static constexpr int kWidthPx  = 900;
    static constexpr int kHeightPx = 620;

    DialogoCompositorPlanosObra();

    void load_from_obra(
        const model::Obra& obra,
        const std::vector<connections::PlacaAnclaje3d>* baseplates = nullptr,
        const std::vector<connections::UnionEstructural3d>* connections = nullptr,
        const foundation::ModeloCompletoCimentacion* foundation_model = nullptr);

    void recomponer_en_vivo(
        const model::Obra& obra,
        const std::vector<connections::PlacaAnclaje3d>* baseplates = nullptr,
        const std::vector<connections::UnionEstructural3d>* connections = nullptr,
        const foundation::ModeloCompletoCimentacion* foundation_model = nullptr);

    io::FormatoHojaPlano formato_hoja() const noexcept { return formato_; }
    void set_formato_hoja(io::FormatoHojaPlano f) noexcept { formato_ = f; }

    double denominador_escala() const noexcept { return escala_; }
    void set_denominador_escala(double esc) noexcept { escala_ = std::clamp(esc, 10.0, 1000.0); }

    io::TipoPlanoObra tipo_plano_activo() const noexcept { return tipo_activo_; }
    void set_tipo_plano_activo(io::TipoPlanoObra t) noexcept { tipo_activo_ = t; }

    // Selección múltiple de tipos de planos a incluir y detalles constructivos (`EAC`, `EAM`, `CSZ`, `CCP`)
    bool incluir_estructura_3d() const noexcept { return inc_estructura_3d_; }
    void set_incluir_estructura_3d(bool v) noexcept { inc_estructura_3d_ = v; }
    bool incluir_porticos_vigas() const noexcept { return inc_porticos_; }
    void set_incluir_porticos_vigas(bool v) noexcept { inc_porticos_ = v; }
    bool incluir_cuadro_pilares() const noexcept { return inc_pilares_; }
    void set_incluir_cuadro_pilares(bool v) noexcept { inc_pilares_ = v; }
    bool incluir_uniones_metalicas() const noexcept { return inc_uniones_; }
    void set_incluir_uniones_metalicas(bool v) noexcept { inc_uniones_ = v; }
    bool incluir_placas_anclaje() const noexcept { return inc_placas_; }
    void set_incluir_placas_anclaje(bool v) noexcept { inc_placas_ = v; }
    bool incluir_planta_cimentacion() const noexcept { return inc_cimentacion_; }
    void set_incluir_planta_cimentacion(bool v) noexcept { inc_cimentacion_ = v; }
    bool incluir_cuadro_mediciones() const noexcept { return inc_mediciones_; }
    void set_incluir_cuadro_mediciones(bool v) noexcept { inc_mediciones_ = v; }

    const std::vector<std::string>& codigos_detalles_constructivos() const noexcept { return detalles_codigos_; }
    void toggle_detalle_constructivo(std::string_view codigo);
    bool tiene_detalle_constructivo(std::string_view codigo) const noexcept;

    io::CajetinPlano& cajetin_mut() noexcept { return cajetin_; }
    const io::CajetinPlano& cajetin() const noexcept { return cajetin_; }

    const io::HojaPlanoCompuesta& hoja_compuesta() const noexcept { return hoja_actual_; }
    const io::ResumenMedicionEstructura& medicion_estructura() const noexcept { return medicion_actual_; }

    std::string exportar_dxf() const;
    std::string exportar_svg_dwg() const;
    std::string exportar_pdf() const;
    bool exportar_a_fichero(const std::filesystem::path& path,
                            std::string_view formato_ext,
                            std::string& out_payload) const;

    static std::string_view nombre_formato_hoja(io::FormatoHojaPlano f) noexcept;
    static std::string_view nombre_tipo_plano(io::TipoPlanoObra t) noexcept;
    const std::string& ultimo_mensaje() const noexcept { return ultimo_mensaje_; }

private:
    io::FormatoHojaPlano formato_{io::FormatoHojaPlano::ISO_A1};
    double escala_{100.0};
    io::TipoPlanoObra tipo_activo_{io::TipoPlanoObra::Estructura3D};

    bool inc_estructura_3d_{true};
    bool inc_porticos_{true};
    bool inc_pilares_{true};
    bool inc_uniones_{true};
    bool inc_placas_{true};
    bool inc_cimentacion_{true};
    bool inc_mediciones_{true};

    std::vector<std::string> detalles_codigos_{"EAC001", "CSZ002"};
    io::CajetinPlano cajetin_{};
    io::HojaPlanoCompuesta hoja_actual_{};
    io::ResumenMedicionEstructura medicion_actual_{};
    std::string ultimo_mensaje_;
};

// ============================================================================
// FASE 19 (A-052, A-053, A-054 / P-20.1, P-20.2, P-20.3 / T-037, T-038, T-039):
//   - A-052: Diálogo Modal Interactivo de Creación y Gestión de Vistas 2D/3D MDI
//            (`Ventana_AbrirNueva`, `Ventana_2D`, `Ventana_3D`, `Ventana_Seleccionar`, `dispoMDI.dll`)
//   - A-053: Diálogo Modal Interactivo de Gestión de Piezas, Agrupaciones de Barras y
//            Grupos de Flecha (`Barra_CrearPieza`, `Barra_Agrupar`, `Barra_Desagrupar`,
//            `Barra_Crear_grupo_flecha`, `compflecha.dll`)
//   - A-054: Diálogo Modal Interactivo de Configuración de Listados de Obra por Capítulos
//            (`Archivo_Listados`, `Ayuda_MemoriaCalculo`, `listados.dll`, `plalist.dll`)
// ============================================================================

/**
 * @brief Modo de creación de nueva ventana en `DialogoGestionVistasMdi` (`dispoMDI` / `entornop.dll`).
 */
enum class ModoCreacionVistaMdi : std::uint8_t {
    Vista3dGeneral = 0,         ///< (1) Vista 3D general de la estructura completa
    Vista3dParcialSeleccion = 1,///< (1b) Vista 3D parcial de elementos seleccionados
    Vista2dOrtogonalXY = 2,     ///< (2a) Vista 2D ortogonal paralela a XY (planta a cota Z)
    Vista2dOrtogonalXZ = 3,     ///< (2b) Vista 2D ortogonal paralela a XZ (pórtico en Y)
    Vista2dOrtogonalYZ = 4,     ///< (2c) Vista 2D ortogonal paralela a YZ (pórtico en X)
    Vista2dPlano3Puntos = 5,    ///< (3a) Vista 2D de plano inclinado definido por 3 puntos
    Vista2dPortico2Nudos = 6    ///< (3b) Vista 2D de pórtico vertical definido entre 2 nudos
};

/**
 * @brief Diálogo modal interactivo de Creación y Gestión de Vistas 2D/3D MDI
 * (`Ventana_AbrirNueva`, `Ventana_2D`, `Ventana_3D`, `Ventana_Seleccionar`, `dispoMDI.dll` /
 * `ActiveModalDialog::GestionVistasMdi` — Fase 19 / A-052).
 */
class DialogoGestionVistasMdi {
public:
    static constexpr int kWidthPx  = 820;
    static constexpr int kHeightPx = 540;

    void load_from_mdi(
        const model::Obra& obra,
        const cad::MdiViewManager& mdi_manager,
        std::vector<std::uint32_t> selected_bar_ids = {},
        ModoCreacionVistaMdi initial_mode = ModoCreacionVistaMdi::Vista3dGeneral);

    ModoCreacionVistaMdi modo_creacion() const noexcept { return modo_creacion_; }
    void set_modo_creacion(ModoCreacionVistaMdi m) noexcept;

    const std::string& titulo_nueva_vista() const noexcept { return titulo_nueva_vista_; }
    void set_titulo_nueva_vista(std::string t) { titulo_nueva_vista_ = std::move(t); }

    double coordenada_plano_ortogonal_m() const noexcept { return coord_ortogonal_m_; }
    void set_coordenada_plano_ortogonal_m(double c_m) noexcept { coord_ortogonal_m_ = c_m; }

    const core::Vec3d& punto_1_plano() const noexcept { return p1_plano_; }
    void set_punto_1_plano(const core::Vec3d& p) noexcept { p1_plano_ = p; }
    const core::Vec3d& punto_2_plano() const noexcept { return p2_plano_; }
    void set_punto_2_plano(const core::Vec3d& p) noexcept { p2_plano_ = p; }
    const core::Vec3d& punto_3_plano() const noexcept { return p3_plano_; }
    void set_punto_3_plano(const core::Vec3d& p) noexcept { p3_plano_ = p; }
    void set_puntos_plano_inclinado(const core::Vec3d& p1, const core::Vec3d& p2, const core::Vec3d& p3) noexcept {
        p1_plano_ = p1;
        p2_plano_ = p2;
        p3_plano_ = p3;
    }

    std::uint32_t nudo_portico_a_id() const noexcept { return nudo_portico_a_id_; }
    void set_nudo_portico_a_id(std::uint32_t nid) noexcept { nudo_portico_a_id_ = nid; }
    std::uint32_t nudo_portico_b_id() const noexcept { return nudo_portico_b_id_; }
    void set_nudo_portico_b_id(std::uint32_t nid) noexcept { nudo_portico_b_id_ = nid; }
    void set_nudos_portico(std::uint32_t nudo_a_id, std::uint32_t nudo_b_id) noexcept {
        nudo_portico_a_id_ = nudo_a_id;
        nudo_portico_b_id_ = nudo_b_id;
    }

    const std::vector<std::uint32_t>& barras_seleccionadas_ids() const noexcept { return selected_bar_ids_; }
    void set_barras_seleccionadas_ids(std::vector<std::uint32_t> ids) { selected_bar_ids_ = std::move(ids); }

    // Crea la nueva vista configurada en MdiViewManager y la activa
    std::uint32_t crear_nueva_vista(const model::Obra& obra, cad::MdiViewManager& mdi_manager);

    // Selector y gestor de ventanas MDI abiertas
    std::size_t selected_view_index() const noexcept { return selected_view_idx_; }
    void set_selected_view_index(const cad::MdiViewManager& mdi_manager, std::size_t idx) noexcept;
    std::uint32_t selected_view_id(const cad::MdiViewManager& mdi_manager) const noexcept;

    const std::string& edit_rename_title() const noexcept { return edit_rename_title_; }
    void set_edit_rename_title(std::string title) { edit_rename_title_ = std::move(title); }

    bool activar_vista_seleccionada(cad::MdiViewManager& mdi_manager);
    bool renombrar_vista_seleccionada(cad::MdiViewManager& mdi_manager, std::string_view nuevo_titulo = "");
    bool cerrar_vista_seleccionada(cad::MdiViewManager& mdi_manager);

    void disponer_cascada(cad::MdiViewManager& mdi_manager);
    void disponer_mosaico_horizontal(cad::MdiViewManager& mdi_manager);
    void disponer_mosaico_vertical(cad::MdiViewManager& mdi_manager);
    void disponer_ordenar_cuadricula(cad::MdiViewManager& mdi_manager);

    static std::string_view nombre_modo_creacion(ModoCreacionVistaMdi m) noexcept;
    static std::string_view nombre_tipo_vista_mdi(cad::MdiViewType t) noexcept;
    const std::string& ultimo_mensaje() const noexcept { return ultimo_mensaje_; }

private:
    ModoCreacionVistaMdi modo_creacion_{ModoCreacionVistaMdi::Vista3dGeneral};
    std::string titulo_nueva_vista_{"Vista 3D General"};
    double coord_ortogonal_m_{0.0};
    core::Vec3d p1_plano_{0.0, 0.0, 6.0};
    core::Vec3d p2_plano_{8.0, 0.0, 8.0};
    core::Vec3d p3_plano_{8.0, 12.0, 8.0};
    std::uint32_t nudo_portico_a_id_{1};
    std::uint32_t nudo_portico_b_id_{2};
    std::vector<std::uint32_t> selected_bar_ids_;
    std::size_t selected_view_idx_{0};
    std::string edit_rename_title_{"Vista 3D"};
    std::string ultimo_mensaje_;
};

/**
 * @brief Resultado de comprobación combinada de un `GrupoFlecha` (`compflecha.dll` — Fase 19 / A-053).
 */
struct ResultadoComprobacionGrupoFlecha {
    std::uint32_t grupo_flecha_id{0};
    std::string nombre_grupo;
    double longitud_total_m{0.0};
    model::TipoMedicionFlecha tipo_medicion{model::TipoMedicionFlecha::SecanteEntreExtremos};
    double divisor_limite_l_n{300.0};
    double flecha_admisible_mm{0.0};
    double flecha_maxima_calculada_mm{0.0};
    double aprovechamiento_pct{0.0};
    bool cumple{true};
    std::string resumen;
};

/**
 * @brief Diálogo modal interactivo de Gestión de Piezas, Agrupaciones de Barras y Grupos de Flecha
 * (`Barra_CrearPieza`, `Barra_Agrupar`, `Barra_Desagrupar`, `Barra_Crear_grupo_flecha`, `compflecha.dll` /
 * `ActiveModalDialog::PiezasAgrupacionesFlecha` — Fase 19 / A-053).
 */
class DialogoPiezasAgrupacionesFlecha {
public:
    static constexpr int kWidthPx  = 860;
    static constexpr int kHeightPx = 560;

    void load_from_obra(
        const model::Obra& obra,
        const solver::SolverSummary* solver_summary = nullptr,
        std::vector<std::uint32_t> target_barra_ids = {},
        std::size_t initial_tab = 0);

    std::size_t active_tab_index() const noexcept { return active_tab_idx_; }
    void set_active_tab_index(std::size_t tab) noexcept { active_tab_idx_ = tab % 3; }

    const std::vector<std::uint32_t>& target_barra_ids() const noexcept { return target_barra_ids_; }
    void set_target_barra_ids(std::vector<std::uint32_t> ids) { target_barra_ids_ = std::move(ids); }

    // --- Pestaña 0: Piezas continuas (`PiezaEstructural`, `Barra_CrearPieza`) ---
    const std::string& nombre_nueva_pieza() const noexcept { return nombre_nueva_pieza_; }
    void set_nombre_nueva_pieza(std::string n) { nombre_nueva_pieza_ = std::move(n); }
    std::size_t selected_pieza_index() const noexcept { return selected_pieza_idx_; }
    void set_selected_pieza_index(std::size_t idx) noexcept { selected_pieza_idx_ = idx; }

    std::uint32_t crear_pieza_continua(model::Obra& obra, const std::vector<std::uint32_t>& barra_ids = {});
    bool dividir_pieza_seleccionada(model::Obra& obra);
    bool dividir_pieza_por_id(model::Obra& obra, std::uint32_t pieza_id);

    // --- Pestaña 1: Agrupaciones de barras (`AgrupacionBarras`, `Barra_Agrupar`, `Barra_Desagrupar`) ---
    const std::string& nombre_nueva_agrupacion() const noexcept { return nombre_nueva_agrupacion_; }
    void set_nombre_nueva_agrupacion(std::string n) { nombre_nueva_agrupacion_ = std::move(n); }
    const std::string& perfil_agrupacion() const noexcept { return perfil_agrupacion_; }
    void set_perfil_agrupacion(std::string p) { if (!p.empty()) perfil_agrupacion_ = std::move(p); }
    const std::string& material_agrupacion() const noexcept { return material_agrupacion_; }
    void set_material_agrupacion(std::string m) { if (!m.empty()) material_agrupacion_ = std::move(m); }
    std::size_t selected_agrupacion_index() const noexcept { return selected_agrupacion_idx_; }
    void set_selected_agrupacion_index(std::size_t idx) noexcept { selected_agrupacion_idx_ = idx; }

    std::uint32_t agrupar_barras_seleccionadas(model::Obra& obra, const std::vector<std::uint32_t>& barra_ids = {});
    bool desagrupar_seleccionada(model::Obra& obra);
    bool desagrupar_por_id(model::Obra& obra, std::uint32_t agrupacion_id);
    bool aplicar_perfil_y_material_a_agrupacion(
        model::Obra& obra,
        std::uint32_t agrupacion_id,
        std::string_view nuevo_perfil,
        std::string_view nuevo_material);

    // --- Pestaña 2: Grupos de flecha (`GrupoFlecha`, `Barra_Crear_grupo_flecha`, `compflecha.dll`) ---
    model::TipoMedicionFlecha tipo_medicion_flecha() const noexcept { return tipo_medicion_flecha_; }
    void set_tipo_medicion_flecha(model::TipoMedicionFlecha t) noexcept { tipo_medicion_flecha_ = t; }
    double divisor_limite_flecha_l_n() const noexcept { return divisor_limite_flecha_l_n_; }
    void set_divisor_limite_flecha_l_n(double div_l_n) noexcept {
        divisor_limite_flecha_l_n_ = std::clamp(div_l_n, 50.0, 2000.0);
    }
    std::size_t selected_grupo_flecha_index() const noexcept { return selected_grupo_flecha_idx_; }
    void set_selected_grupo_flecha_index(std::size_t idx) noexcept { selected_grupo_flecha_idx_ = idx; }

    std::uint32_t crear_grupo_flecha_continuo(model::Obra& obra, const std::vector<std::uint32_t>& barra_ids = {});
    bool eliminar_grupo_flecha_por_id(model::Obra& obra, std::uint32_t grupo_id);
    ResultadoComprobacionGrupoFlecha comprobar_flecha_combinada_grupo(
        const model::Obra& obra,
        const solver::SolverSummary& solver_summary,
        std::uint32_t grupo_id = 0);
    const std::vector<ResultadoComprobacionGrupoFlecha>& resultados_grupos_flecha() const noexcept {
        return resultados_flecha_;
    }
    const ResultadoComprobacionGrupoFlecha& ultima_comprobacion_flecha() const noexcept {
        return ultima_comprobacion_flecha_;
    }

    static std::string_view nombre_tipo_medicion_flecha(model::TipoMedicionFlecha t) noexcept;
    const std::string& ultimo_mensaje() const noexcept { return ultimo_mensaje_; }

private:
    std::size_t active_tab_idx_{0};
    std::vector<std::uint32_t> target_barra_ids_;

    // Pestaña 0: Piezas
    std::string nombre_nueva_pieza_{"Pieza continua"};
    std::size_t selected_pieza_idx_{0};

    // Pestaña 1: Agrupaciones
    std::string nombre_nueva_agrupacion_{"Agrupación de barras"};
    std::string perfil_agrupacion_{"IPE 300"};
    std::string material_agrupacion_{"S275"};
    std::size_t selected_agrupacion_idx_{0};

    // Pestaña 2: Grupos de flecha
    model::TipoMedicionFlecha tipo_medicion_flecha_{model::TipoMedicionFlecha::SecanteEntreExtremos};
    double divisor_limite_flecha_l_n_{300.0};
    std::size_t selected_grupo_flecha_idx_{0};
    std::vector<ResultadoComprobacionGrupoFlecha> resultados_flecha_;
    ResultadoComprobacionGrupoFlecha ultima_comprobacion_flecha_{};

    std::string ultimo_mensaje_;
};

/**
 * @brief Diálogo modal interactivo de Configuración de Listados de Obra por Capítulos
 * (`Archivo_Listados`, `Ayuda_MemoriaCalculo`, `listados.dll`, `plalist.dll` /
 * `ActiveModalDialog::ConfiguradorListadosObra` — Fase 19 / A-054).
 */
class DialogoConfiguradorListadosObra {
public:
    static constexpr int kWidthPx  = 920;
    static constexpr int kHeightPx = 620;

    struct SeleccionCapituloItem {
        io::CapituloListadoObra capitulo{io::CapituloListadoObra::DatosGeneralesYNormativa};
        std::string codigo;
        std::string titulo;
        bool incluido{true};
    };

    DialogoConfiguradorListadosObra();

    void load_from_obra(
        const model::Obra& obra,
        const solver::SolverSummary* solver_summary = nullptr,
        const codes::ResumenComprobacionObra* design_summary = nullptr,
        const std::vector<connections::PlacaAnclaje3d>* baseplates = nullptr,
        const std::vector<connections::UnionEstructural3d>* connections = nullptr,
        const foundation::ModeloCompletoCimentacion* foundation_model = nullptr);

    const std::vector<SeleccionCapituloItem>& capitulos_configurables() const noexcept { return items_; }
    std::vector<SeleccionCapituloItem>& capitulos_configurables_mut() noexcept { return items_; }

    bool is_capitulo_incluido(io::CapituloListadoObra cap) const noexcept;
    void set_capitulo_incluido(io::CapituloListadoObra cap, bool incluido) noexcept;
    void toggle_capitulo(io::CapituloListadoObra cap) noexcept;
    void toggle_capitulo_index(std::size_t idx) noexcept;
    void seleccionar_todos_los_capitulos(bool incluir_todos = true) noexcept;
    std::vector<io::CapituloListadoObra> capitulos_seleccionados() const;

    io::FormatoExportacionListado formato_activo() const noexcept { return formato_activo_; }
    void set_formato_activo(io::FormatoExportacionListado fmt) noexcept { formato_activo_ = fmt; }

    const io::DocumentoListadoObra& regenerar_previsualizacion(
        const model::Obra& obra,
        const solver::SolverSummary* solver_summary = nullptr,
        const codes::ResumenComprobacionObra* design_summary = nullptr,
        const std::vector<connections::PlacaAnclaje3d>* baseplates = nullptr,
        const std::vector<connections::UnionEstructural3d>* connections = nullptr,
        const foundation::ModeloCompletoCimentacion* foundation_model = nullptr);

    const io::DocumentoListadoObra& documento_actual() const noexcept { return documento_actual_; }
    const std::string& texto_previsualizacion() const noexcept { return preview_text_; }

    std::string exportar_en_formato(io::FormatoExportacionListado fmt) const;
    std::string exportar_formato_activo() const { return exportar_en_formato(formato_activo_); }
    bool exportar_a_fichero(
        const std::filesystem::path& path,
        io::FormatoExportacionListado fmt,
        std::string& out_payload) const;

    static std::string_view nombre_capitulo(io::CapituloListadoObra cap) noexcept;
    static std::string_view nombre_formato(io::FormatoExportacionListado fmt) noexcept;
    const std::string& ultimo_mensaje() const noexcept { return ultimo_mensaje_; }

private:
    std::vector<SeleccionCapituloItem> items_;
    io::FormatoExportacionListado formato_activo_{io::FormatoExportacionListado::HTML};
    io::DocumentoListadoObra documento_actual_{};
    std::string preview_text_;
    std::string ultimo_mensaje_;
};

// ============================================================================
// FASE 20 (A-055, A-056, A-057 / P-21.1, P-21.2, P-21.3 / T-040, T-041, T-042):
//   - A-055: Diálogo Modal Interactivo de Gestión de Diafragmas Rígidos de Planta y
//            Ligaduras de Desplazamiento entre Nudos (`opc_diafragmas`,
//            `mod_ed_diafragma_nudo`, `gen_diafrags`, `Nudo_Ligaduras`, `calcesf.dll`)
//   - A-056: Diálogo Modal Interactivo de Comprobación Normativa ELU/ELS/Fuego por Barra,
//            Selección de Perfil en Serie y Listado Justificado Artículo por Artículo
//            (`Calculo_comprueba_elementos`, `Calculo_comprobaciones_ELU`,
//             `compsec.dll`, `gestcomp.dll`, `perfil2.dll`)
//   - A-057: Diálogo Modal Interactivo de Vinculación, Actualización y Compartición con
//            BIMserver.center (`vincular_bim`, `desvincular_BIM`, `actualizar_bim`,
//            `exportar_bim`, `bimcenter.dll`, `bimifc.dll`)
// ============================================================================

/**
 * @brief Resultado del cálculo del Centro de Masas y Centro de Rigidez de un
 * `DiafragmaRigidoPlanta` (`calcesf.dll`: `esport3d_diafragma_crea`, `cyopensees.dll`: `cyosdiafrigid_crea` — Fase 20 / A-055).
 */
struct CentroMasasRigidezDiafragma {
    std::uint32_t diafragma_id{0};
    std::string nombre_diafragma;
    double cota_z_m{0.0};
    std::size_t num_nudos{0};
    core::Vec3d centro_masas_m{0.0, 0.0, 0.0};
    core::Vec3d centro_rigidez_m{0.0, 0.0, 0.0};
    double excentricidad_ex_m{0.0};
    double excentricidad_ey_m{0.0};
    double masa_total_planta_t{0.0};
    double rigidez_lateral_kx_kn_m{0.0};
    double rigidez_lateral_ky_kn_m{0.0};
    std::string resumen;
};

/**
 * @brief Diálogo modal interactivo de Gestión de Diafragmas Rígidos de Planta y
 * Ligaduras de Desplazamiento entre Nudos (`opc_diafragmas`, `mod_ed_diafragma_nudo`,
 * `gen_diafrags`, `Nudo_Ligaduras`, `calcesf.dll` /
 * `ActiveModalDialog::DiafragmasYLigaduras` — Fase 20 / A-055).
 */
class DialogoDiafragmasYLigaduras {
public:
    static constexpr int kWidthPx  = 860;
    static constexpr int kHeightPx = 560;

    void load_from_obra(
        const model::Obra& obra,
        std::vector<std::uint32_t> target_nudo_ids = {},
        std::size_t initial_tab = 0);

    std::size_t active_tab_index() const noexcept { return active_tab_idx_; }
    void set_active_tab_index(std::size_t tab) noexcept { active_tab_idx_ = tab % 2; }

    const std::vector<std::uint32_t>& target_nudo_ids() const noexcept { return target_nudo_ids_; }
    void set_target_nudo_ids(std::vector<std::uint32_t> ids) { target_nudo_ids_ = std::move(ids); }

    // --- Pestaña 0: Diafragmas rígidos de planta (`DiafragmaRigidoPlanta`) ---
    const std::string& nombre_diafragma() const noexcept { return nombre_diafragma_; }
    void set_nombre_diafragma(std::string n) { nombre_diafragma_ = std::move(n); }
    double cota_z_diafragma_m() const noexcept { return cota_z_diafragma_m_; }
    void set_cota_z_diafragma_m(double z_m) noexcept { cota_z_diafragma_m_ = z_m; }
    double tolerancia_z_m() const noexcept { return tolerancia_z_m_; }
    void set_tolerancia_z_m(double tol_m) noexcept { tolerancia_z_m_ = std::clamp(tol_m, 1e-4, 2.0); }
    bool diafragma_activo() const noexcept { return diafragma_activo_; }
    void set_diafragma_activo(bool act) noexcept { diafragma_activo_ = act; }

    std::size_t selected_diafragma_index() const noexcept { return selected_diafragma_idx_; }
    void set_selected_diafragma_index(const model::Obra& obra, std::size_t idx) noexcept;

    std::size_t generar_automaticamente_por_niveles(model::Obra& obra, double tol_z_m = 0.05);
    std::uint32_t crear_diafragma_a_cota_z(
        model::Obra& obra,
        std::string_view nombre,
        double cota_z_m,
        const std::vector<std::uint32_t>& nudo_ids = {});
    bool editar_diafragma_por_id(
        model::Obra& obra,
        std::uint32_t diafragma_id,
        std::string_view nuevo_nombre,
        double nueva_cota_z_m,
        bool activo = true);
    bool eliminar_diafragma_por_id(model::Obra& obra, std::uint32_t diafragma_id);
    bool eliminar_diafragma_seleccionado(model::Obra& obra);
    std::size_t anadir_nudos_a_diafragma(
        model::Obra& obra,
        std::uint32_t diafragma_id,
        const std::vector<std::uint32_t>& nudo_ids);
    std::size_t desvincular_nudos_de_diafragma(
        model::Obra& obra,
        std::uint32_t diafragma_id,
        const std::vector<std::uint32_t>& nudo_ids);
    CentroMasasRigidezDiafragma consultar_centro_masas_y_rigidez(
        const model::Obra& obra,
        std::uint32_t diafragma_id = 0);
    const CentroMasasRigidezDiafragma& ultimo_centro_masas_rigidez() const noexcept {
        return ultimo_centro_;
    }

    // --- Pestaña 1: Ligaduras de desplazamiento (`LigaduraDesplazamientoNudos`) ---
    const std::string& nombre_ligadura() const noexcept { return nombre_ligadura_; }
    void set_nombre_ligadura(std::string n) { nombre_ligadura_ = std::move(n); }
    bool ligar_dx() const noexcept { return ligar_dx_; }
    void set_ligar_dx(bool v) noexcept { ligar_dx_ = v; }
    bool ligar_dy() const noexcept { return ligar_dy_; }
    void set_ligar_dy(bool v) noexcept { ligar_dy_ = v; }
    bool ligar_dz() const noexcept { return ligar_dz_; }
    void set_ligar_dz(bool v) noexcept { ligar_dz_ = v; }
    void set_componentes_ligadura(bool dx, bool dy, bool dz) noexcept {
        ligar_dx_ = dx;
        ligar_dy_ = dy;
        ligar_dz_ = dz;
    }

    std::size_t selected_ligadura_index() const noexcept { return selected_ligadura_idx_; }
    void set_selected_ligadura_index(const model::Obra& obra, std::size_t idx) noexcept;

    std::uint32_t crear_ligadura_desplazamiento(
        model::Obra& obra,
        const std::vector<std::uint32_t>& nudo_ids = {});
    bool editar_ligadura_por_id(
        model::Obra& obra,
        std::uint32_t ligadura_id,
        std::string_view nuevo_nombre,
        const std::vector<std::uint32_t>& nuevos_nudo_ids,
        bool dx,
        bool dy,
        bool dz);
    bool borrar_ligadura_por_id(model::Obra& obra, std::uint32_t ligadura_id);
    bool borrar_ligadura_seleccionada(model::Obra& obra);

    const std::string& ultimo_mensaje() const noexcept { return ultimo_mensaje_; }

private:
    std::size_t active_tab_idx_{0};
    std::vector<std::uint32_t> target_nudo_ids_;

    // Pestaña 0: Diafragmas rígidos
    std::string nombre_diafragma_{"Diafragma Planta +6.00 m"};
    double cota_z_diafragma_m_{6.0};
    double tolerancia_z_m_{0.05};
    bool diafragma_activo_{true};
    std::size_t selected_diafragma_idx_{0};
    CentroMasasRigidezDiafragma ultimo_centro_{};

    // Pestaña 1: Ligaduras de desplazamiento
    std::string nombre_ligadura_{"Ligadura 1"};
    bool ligar_dx_{true};
    bool ligar_dy_{true};
    bool ligar_dz_{false};
    std::size_t selected_ligadura_idx_{0};

    std::string ultimo_mensaje_;
};

/**
 * @brief Diálogo modal interactivo de Comprobación Normativa ELU/ELS/Fuego por Barra,
 * Selección de Perfil en Serie y Listado Justificado Artículo por Artículo
 * (`Calculo_comprueba_elementos`, `Calculo_comprobaciones_ELU`, `compsec.dll`,
 * `gestcomp.dll`, `perfil2.dll` / `ActiveModalDialog::ComprobacionBarraDetallada` — Fase 20 / A-056).
 */
class DialogoComprobacionBarraDetallada {
public:
    static constexpr int kWidthPx  = 940;
    static constexpr int kHeightPx = 630;

    enum class CriterioOrdenTablaSerie : std::uint8_t {
        PorPeso = 0,
        PorAprovechamiento = 1
    };

    void load_for_barra(
        model::Obra& obra,
        const solver::SolverSummary& solver_results,
        std::uint32_t barra_id = 0);

    std::uint32_t barra_activa_id() const noexcept { return barra_activa_id_; }
    std::size_t barra_activa_index() const noexcept { return barra_activa_idx_; }

    bool seleccionar_barra_por_id(
        model::Obra& obra,
        const solver::SolverSummary& solver_results,
        std::uint32_t barra_id);
    bool seleccionar_barra_por_indice(
        model::Obra& obra,
        const solver::SolverSummary& solver_results,
        std::size_t index);
    bool barra_anterior(
        model::Obra& obra,
        const solver::SolverSummary& solver_results);
    bool barra_siguiente(
        model::Obra& obra,
        const solver::SolverSummary& solver_results);

    // (1) Tabla interactiva con todos los perfiles de su serie ordenados por peso o aprovechamiento
    const std::vector<codes::EvaluacionPerfilEnSerie>& tabla_perfiles_serie() const noexcept {
        return tabla_serie_;
    }
    CriterioOrdenTablaSerie criterio_orden_serie() const noexcept { return orden_serie_; }
    void ordenar_tabla_serie(CriterioOrdenTablaSerie criterio);
    std::size_t selected_perfil_serie_index() const noexcept { return selected_serie_idx_; }
    void set_selected_perfil_serie_index(std::size_t idx) noexcept;
    std::string perfil_candidato_seleccionado() const;

    // (2) Desglose de todas las comprobaciones normativas artículo por artículo
    const codes::ResultadoComprobacionBarra& comprobacion_actual() const noexcept {
        return comprobacion_actual_;
    }
    const std::vector<codes::ArticuloComprobacionNormativa>& articulos_comprobacion() const noexcept {
        return comprobacion_actual_.articulos;
    }
    const codes::ArticuloComprobacionNormativa* find_articulo(std::string_view codigo_id) const noexcept;
    std::size_t selected_articulo_index() const noexcept { return selected_articulo_idx_; }
    void set_selected_articulo_index(std::size_t idx) noexcept;

    // (3) Visor del listado justificado extenso con fórmulas y valores numéricos sustituidos
    bool mostrar_listado_extendido() const noexcept { return mostrar_listado_extendido_; }
    void set_mostrar_listado_extendido(bool extendido);
    const std::string& listado_justificado_texto() const noexcept { return listado_justificado_; }

    // (4) Asignación directa de cualquier perfil de la serie a la barra o a su agrupación
    bool aplicar_a_agrupacion() const noexcept { return aplicar_a_agrupacion_; }
    void set_aplicar_a_agrupacion(bool aplicar) noexcept { aplicar_a_agrupacion_ = aplicar; }

    bool asignar_perfil_a_barra_o_agrupacion(
        model::Obra& obra,
        const solver::SolverSummary& solver_results,
        std::string_view perfil_referencia = "",
        bool forzar_aplicar_a_agrupacion = false);

    bool asignar_perfil_optimo_serie(
        model::Obra& obra,
        const solver::SolverSummary& solver_results);

    const std::string& ultimo_mensaje() const noexcept { return ultimo_mensaje_; }

private:
    void evaluate_active_bar(model::Obra& obra, const solver::SolverSummary& solver_results);
    void sort_series_table();

    std::uint32_t barra_activa_id_{0};
    std::size_t barra_activa_idx_{0};
    CriterioOrdenTablaSerie orden_serie_{CriterioOrdenTablaSerie::PorPeso};
    std::vector<codes::EvaluacionPerfilEnSerie> tabla_serie_;
    std::size_t selected_serie_idx_{0};
    std::string perfil_optimo_serie_;

    codes::ResultadoComprobacionBarra comprobacion_actual_{};
    std::size_t selected_articulo_idx_{0};
    bool mostrar_listado_extendido_{true};
    bool aplicar_a_agrupacion_{true};
    std::string listado_justificado_;
    std::string ultimo_mensaje_;
};

/**
 * @brief Aportación individual dentro de un proyecto OpenBIM de `BIMserver.center`
 * (`bimcenter.dll`: `biceapirest_*`, `bicecontrol_*` — Fase 20 / A-057).
 */
struct AportacionBimServer {
    std::string id_aportacion;
    std::string nombre_aplicacion;
    std::string disciplina;
    std::string fichero_ifc;
    std::string fichero_gltf;
    std::string version_revision;
    std::string fecha_actualizacion;
    bool vinculada{true};
    bool tiene_cambios_pendientes{false};
};

/**
 * @briefResultado de la exportación/compartición simultánea del paquete OpenBIM
 * (`IFC4`/`IFC2x3` + `glTF 2.0` + memoria `PDF`) en el directorio del proyecto (`exportar_bim` — Fase 20 / A-057).
 */
struct PaqueteExportacionOpenBim {
    bool exito{false};
    std::filesystem::path directorio_proyecto;
    std::filesystem::path ruta_ifc;
    std::filesystem::path ruta_gltf;
    std::filesystem::path ruta_memoria_pdf;
    std::string payload_ifc;
    std::string payload_gltf;
    std::string payload_memoria_pdf;
    std::size_t bytes_totales_escritos{0};
    std::string resumen;
};

/**
 * @brief Diálogo modal interactivo de Vinculación, Actualización y Compartición con
 * BIMserver.center (`vincular_bim`, `desvincular_BIM`, `actualizar_bim`, `exportar_bim`,
 * `bimcenter.dll`, `bimifc.dll` / `ActiveModalDialog::BimServerCenter` — Fase 20 / A-057).
 */
class DialogoBimServerCenter {
public:
    static constexpr int kWidthPx  = 880;
    static constexpr int kHeightPx = 580;

    DialogoBimServerCenter();

    void load_from_obra(
        const model::Obra& obra,
        std::string_view comando_inicial = "exportar_bim");

    // 1. Selección / Creación de proyecto en BIMserver.center
    const std::string& usuario_cuenta() const noexcept { return usuario_cuenta_; }
    void set_usuario_cuenta(std::string u) { usuario_cuenta_ = std::move(u); }

    const std::string& proyecto_activo_id() const noexcept { return proyecto_id_; }
    const std::string& nombre_proyecto_bim() const noexcept { return nombre_proyecto_bim_; }
    void set_nombre_proyecto_bim(std::string n) { nombre_proyecto_bim_ = std::move(n); }

    const std::vector<std::string>& proyectos_disponibles() const noexcept { return proyectos_disponibles_; }
    bool seleccionar_proyecto_existente(std::size_t index);
    bool seleccionar_proyecto_por_nombre(std::string_view nombre);
    std::string crear_nuevo_proyecto_bim(std::string_view nombre, std::string_view descripcion = "");

    // 2. Vinculación / Desvinculación de modelo arquitectónico iniciador IFC (`vincular_bim` / `desvincular_BIM`)
    bool vinculado_a_proyecto_bim() const noexcept { return vinculado_; }
    const std::string& ruta_ifc_iniciador() const noexcept { return ruta_ifc_iniciador_; }
    void set_ruta_ifc_iniciador(std::string ruta) { ruta_ifc_iniciador_ = std::move(ruta); }

    bool vincular_modelo_iniciador_ifc(
        model::Obra& obra,
        std::string_view ruta_o_contenido_ifc = "",
        bool importar_geometria_si_procede = false);
    bool desvincular_proyecto_bim();

    // 3. Consulta y sincronización de cambios de aportaciones (`actualizar_bim`)
    const std::vector<AportacionBimServer>& aportaciones_proyecto() const noexcept { return aportaciones_; }
    std::size_t consultar_y_sincronizar_aportaciones(model::Obra& obra);

    // 4. Exportación / Compartición simultánea del paquete OpenBIM (`exportar_bim`: IFC4/IFC2x3 + glTF 2.0 + PDF)
    io::VersionEsquemaIfc version_esquema_ifc() const noexcept { return version_ifc_; }
    void set_version_esquema_ifc(io::VersionEsquemaIfc v) noexcept { version_ifc_ = v; }
    bool incluir_modelo_3d_gltf() const noexcept { return incluir_gltf_; }
    void set_incluir_modelo_3d_gltf(bool inc) noexcept { incluir_gltf_ = inc; }
    bool incluir_memoria_calculo_pdf() const noexcept { return incluir_memoria_pdf_; }
    void set_incluir_memoria_calculo_pdf(bool inc) noexcept { incluir_memoria_pdf_ = inc; }

    const std::filesystem::path& directorio_exportacion() const noexcept { return directorio_exportacion_; }
    void set_directorio_exportacion(std::filesystem::path dir) { directorio_exportacion_ = std::move(dir); }

    const std::string& nombre_aportacion() const noexcept { return nombre_aportacion_; }
    void set_nombre_aportacion(std::string n) { nombre_aportacion_ = std::move(n); }

    PaqueteExportacionOpenBim exportar_y_compartir_paquete_openbim(
        const model::Obra& obra,
        const solver::SolverSummary* solver_summary = nullptr,
        const codes::ResumenComprobacionObra* design_summary = nullptr,
        const std::vector<connections::PlacaAnclaje3d>* baseplates = nullptr,
        const std::vector<connections::UnionEstructural3d>* connections = nullptr,
        const foundation::ModeloCompletoCimentacion* foundation_model = nullptr,
        bool escribir_en_disco = true);

    const PaqueteExportacionOpenBim& ultimo_paquete_exportado() const noexcept {
        return ultimo_paquete_;
    }
    const std::string& ultimo_mensaje() const noexcept { return ultimo_mensaje_; }

private:
    std::string usuario_cuenta_{"ingenieria@bimserver.center"};
    std::string proyecto_id_{"BIM-2027-001"};
    std::string nombre_proyecto_bim_{"Nave Industrial OpenBIM 2027"};
    std::string descripcion_proyecto_bim_{"Proyecto estructural sincronizado con CYPE 3D (CypeClon C++20)"};
    std::vector<std::string> proyectos_disponibles_;

    bool vinculado_{true};
    std::string ruta_ifc_iniciador_{"Arquitectura_Iniciador.ifc"};
    std::vector<AportacionBimServer> aportaciones_;

    io::VersionEsquemaIfc version_ifc_{io::VersionEsquemaIfc::IFC4_ADD2_TC1};
    bool incluir_gltf_{true};
    bool incluir_memoria_pdf_{true};
    std::string nombre_aportacion_{"Estructura_CYPE3D"};
    std::filesystem::path directorio_exportacion_{"bimserver_export"};
    PaqueteExportacionOpenBim ultimo_paquete_{};
    std::string ultimo_mensaje_;
};

// ============================================================================
// FASE 21 (A-058, A-059, A-060 / P-22.1, P-22.2, P-22.3 / T-043, T-044, T-045):
//   - A-058: Diálogo Modal Interactivo de Gestión de Hipótesis de Carga Adicionales,
//            Simultaneidad/Compatibilidad y Tablas de Combinaciones ELU/ELS
//            (`ghipocal.dll`, `sestlim.dll`, `combs.dll`, `Carga_hipotesis_vista`)
//   - A-059: Diálogo Modal Interactivo de Gestión de Plantillas DXF/DWG 2D/3D de Referencia
//            (`Planos_PlantillasDXF`, `dxflib.dll`, `cyplanobj.dll`) y Escalas/Filtro de
//            Visualización de Cargas (`Carga_escalas`, `Carga_hipotesis_vista`, `Carga_visible`)
//   - A-060: Diálogo Modal Interactivo de Análisis de Estabilidad Global (Modos de Pandeo Lineal
//            lambda_cr) y Análisis Sísmico Dinámico Modal Espectral
//            (`Calculo_CalcModal`, `Calculo_CalcPan`, `Calculo_sismo_dinamico`,
//             `sismocal.dll`, `cyopensees.dll`)
// ============================================================================

/**
 * @brief Diálogo modal interactivo de Gestión de Hipótesis de Carga Adicionales,
 * Simultaneidad/Compatibilidad y Tablas de Combinaciones ELU/ELS
 * (`ghipocal.dll`, `sestlim.dll`, `combs.dll`, `Carga_hipotesis_vista` /
 * `ActiveModalDialog::HipotesisYCombinaciones` — Fase 21 / A-058).
 */
class DialogoHipotesisYCombinaciones {
public:
    static constexpr int kWidthPx  = 920;
    static constexpr int kHeightPx = 610;

    void load_from_obra(const model::Obra& obra, std::size_t initial_tab = 0);
    bool apply_to_obra(model::Obra& obra);

    std::size_t active_tab_index() const noexcept { return active_tab_idx_; }
    void set_active_tab_index(std::size_t tab) noexcept { active_tab_idx_ = tab % 2; }

    // --- Pestaña 0: Hipótesis de carga y simultaneidad (`HipotesisCarga`) ---
    const std::vector<codes::HipotesisCargaSpec>& hipotesis() const noexcept { return hipotesis_; }
    std::size_t selected_hipotesis_index() const noexcept { return selected_hip_idx_; }
    void set_selected_hipotesis_index(std::size_t idx) noexcept;

    const std::string& borrador_codigo() const noexcept { return draft_codigo_; }
    void set_borrador_codigo(std::string c) { draft_codigo_ = std::move(c); }
    const std::string& borrador_descripcion() const noexcept { return draft_descripcion_; }
    void set_borrador_descripcion(std::string d) { draft_descripcion_ = std::move(d); }

    codes::NaturalezaHipotesis borrador_naturaleza() const noexcept { return draft_naturaleza_; }
    void set_borrador_naturaleza(codes::NaturalezaHipotesis nat) noexcept;

    codes::DisposicionHipotesis borrador_disposicion() const noexcept { return draft_disposicion_; }
    void set_borrador_disposicion(codes::DisposicionHipotesis disp) noexcept { draft_disposicion_ = disp; }

    codes::CodigoCategoriaUso borrador_categoria_uso() const noexcept { return draft_categoria_uso_; }
    void set_borrador_categoria_uso(codes::CodigoCategoriaUso cat) noexcept { draft_categoria_uso_ = cat; }

    std::uint32_t borrador_grupo_incompatibilidad() const noexcept { return draft_grupo_incomp_; }
    void set_borrador_grupo_incompatibilidad(std::uint32_t g) noexcept { draft_grupo_incomp_ = g; }

    std::uint32_t crear_hipotesis_adicional(
        model::Obra& obra,
        std::string_view codigo = "",
        std::string_view descripcion = "",
        codes::NaturalezaHipotesis naturaleza = codes::NaturalezaHipotesis::SobrecargaUso,
        codes::DisposicionHipotesis disposicion = codes::DisposicionHipotesis::Compatible,
        codes::CodigoCategoriaUso categoria_uso = codes::CodigoCategoriaUso::B_Administrativo,
        std::uint32_t grupo_incompatibilidad = 0);

    bool editar_hipotesis_por_id(
        model::Obra& obra,
        std::uint32_t hipotesis_id,
        std::string_view nuevo_codigo,
        std::string_view nueva_descripcion,
        codes::NaturalezaHipotesis naturaleza,
        codes::DisposicionHipotesis disposicion,
        codes::CodigoCategoriaUso categoria_uso = codes::CodigoCategoriaUso::G1_CubiertaConservacion,
        std::uint32_t grupo_incompatibilidad = 0);

    bool editar_hipotesis_seleccionada(model::Obra& obra);
    bool eliminar_hipotesis_por_id(model::Obra& obra, std::uint32_t hipotesis_id);
    bool eliminar_hipotesis_seleccionada(model::Obra& obra);

    // --- Pestaña 1: Generador y visor de combinaciones normativas (`CombinacionEstadosLimite`) ---
    codes::ParametrosGeneracionCombinaciones& parametros_combinaciones_mut() noexcept { return params_comb_; }
    const codes::ParametrosGeneracionCombinaciones& parametros_combinaciones() const noexcept { return params_comb_; }

    void set_coeficientes_parciales_elu(
        double gamma_g_desf,
        double gamma_g_fav,
        double gamma_q_desf,
        double gamma_q_fav = 0.0) noexcept;

    std::size_t regenerar_combinaciones();
    const std::vector<codes::CombinacionGenerada>& todas_las_combinaciones() const noexcept {
        return combinaciones_;
    }

    bool filtro_situacion_activo() const noexcept { return filtro_situacion_activo_; }
    codes::SituacionProyecto situacion_filtro() const noexcept { return situacion_filtro_; }
    void set_filtro_situacion(bool activar, codes::SituacionProyecto sit = codes::SituacionProyecto::ELU_PersistenteTransitoria) noexcept;

    std::vector<codes::CombinacionGenerada> combinaciones_filtradas() const;
    std::vector<codes::CombinacionGenerada> consultar_combinaciones_por_situacion(codes::SituacionProyecto sit) const;

    std::size_t selected_combinacion_index() const noexcept { return selected_comb_idx_; }
    void set_selected_combinacion_index(std::size_t idx) noexcept;

    static std::string_view nombre_naturaleza(codes::NaturalezaHipotesis nat) noexcept;
    static std::string_view nombre_disposicion(codes::DisposicionHipotesis disp) noexcept;
    static std::string_view nombre_situacion_proyecto(codes::SituacionProyecto sit) noexcept;

    const std::string& ultimo_mensaje() const noexcept { return ultimo_mensaje_; }

private:
    void sync_specs_from_obra(const model::Obra& obra);

    std::size_t active_tab_idx_{0};
    std::vector<codes::HipotesisCargaSpec> hipotesis_;
    std::size_t selected_hip_idx_{0};

    std::string draft_codigo_{"Q2"};
    std::string draft_descripcion_{"Sobrecarga de uso adicional"};
    codes::NaturalezaHipotesis draft_naturaleza_{codes::NaturalezaHipotesis::SobrecargaUso};
    codes::DisposicionHipotesis draft_disposicion_{codes::DisposicionHipotesis::Compatible};
    codes::CodigoCategoriaUso draft_categoria_uso_{codes::CodigoCategoriaUso::B_Administrativo};
    std::uint32_t draft_grupo_incomp_{0};

    codes::ParametrosGeneracionCombinaciones params_comb_{};
    std::vector<codes::CombinacionGenerada> combinaciones_;
    bool filtro_situacion_activo_{false};
    codes::SituacionProyecto situacion_filtro_{codes::SituacionProyecto::ELU_PersistenteTransitoria};
    std::size_t selected_comb_idx_{0};
    std::string ultimo_mensaje_;
};

/**
 * @brief Entrada individual de plantilla DXF/DWG 2D/3D de referencia gestionada en el lienzo 3D
 * (`Planos_PlantillasDXF`, `dxflib.dll`: `dxfdatos_*`, `cplbufdb_*`, `cyplanobj.dll` — Fase 21 / A-059).
 */
struct EntradaPlantillaDxf3d {
    std::uint32_t id{1};
    std::string nombre{"Plantilla Planta General"};
    std::string ruta_fichero{"Planta_Arquitectura_Referencia.dxf"};
    bool visible{true};
    bool captura_snap_activa{true};
    double cota_z_elevacion_m{0.0};
    double desplazamiento_dx_m{0.0};
    double desplazamiento_dy_m{0.0};
    double factor_escala{1.0};
    double rotacion_planta_deg{0.0};
    std::vector<cad::DxfLayer> capas;
    std::vector<cad::DxfPointEntity> puntos;
    std::vector<cad::DxfLineEntity> lineas;
};

/**
 * @brief Filtro por tipo de carga para la visualización en la vista 3D
 * (`Carga_escalas`, `Carga_hipotesis_vista`, `Carga_visible` — Fase 21 / A-059).
 */
struct FiltroTipoCargaVista3d {
    bool mostrar_cargas_puntuales_nudos{true};
    bool mostrar_cargas_lineales_barras{true};
    bool mostrar_cargas_superficiales_panyos{true};
    bool mostrar_cargas_laminas{true};
    bool mostrar_cargas_termicas{true};
};

/**
 * @brief Diálogo modal interactivo de Gestión de Plantillas DXF/DWG 2D/3D de Referencia
 * (`Planos_PlantillasDXF`, `dxflib.dll`, `cyplanobj.dll`) y Escalas/Filtro de Visualización de Cargas
 * (`Carga_escalas`, `Carga_hipotesis_vista`, `Carga_visible` /
 * `ActiveModalDialog::PlantillasDxfYEscalasCargas` — Fase 21 / A-059).
 */
class DialogoPlantillasDxfYEscalasCargas {
public:
    static constexpr int kWidthPx  = 900;
    static constexpr int kHeightPx = 590;

    void load_from_obra_and_cad(
        const model::Obra& obra,
        const cad::DxfTemplate& dxf_template,
        const cad::SnapConfig& snap_config,
        std::size_t initial_tab = 0);

    bool apply_to_obra_and_cad(
        model::Obra& obra,
        cad::DxfTemplate& out_dxf_template,
        cad::SnapConfig& out_snap_config);

    std::size_t active_tab_index() const noexcept { return active_tab_idx_; }
    void set_active_tab_index(std::size_t tab) noexcept { active_tab_idx_ = tab % 2; }

    // --- Pestaña 0: Plantillas DXF/DWG de referencia en el lienzo 3D (`DxfTemplateManager`) ---
    const std::vector<EntradaPlantillaDxf3d>& plantillas() const noexcept { return plantillas_; }
    std::size_t selected_plantilla_index() const noexcept { return selected_plantilla_idx_; }
    void set_selected_plantilla_index(std::size_t idx) noexcept;

    std::uint32_t importar_plantilla_dxf(
        std::string_view nombre,
        std::string_view ruta_o_contenido_dxf = "",
        double cota_z_m = 0.0,
        double dx_m = 0.0,
        double dy_m = 0.0,
        double escala = 1.0,
        double rotacion_deg = 0.0);

    bool eliminar_plantilla_por_id(std::uint32_t plantilla_id);
    bool eliminar_plantilla_seleccionada();

    bool set_transformacion_plantilla(
        std::uint32_t plantilla_id,
        double cota_z_m,
        double dx_m,
        double dy_m,
        double escala,
        double rotacion_deg) noexcept;

    bool set_visibilidad_plantilla(std::uint32_t plantilla_id, bool visible) noexcept;
    bool set_visibilidad_capa_dxf(
        std::uint32_t plantilla_id,
        std::string_view nombre_capa,
        bool visible) noexcept;
    bool toggle_visibilidad_capa_plantilla_seleccionada(std::size_t layer_idx) noexcept;

    bool captura_snap_plantilla_dxf() const noexcept { return snap_plantilla_dxf_; }
    void set_captura_snap_plantilla_dxf(
        bool activar,
        cad::DxfTemplate* live_dxf_template = nullptr,
        cad::SnapConfig* live_snap_config = nullptr) noexcept;

    void reconstruir_dxf_template_compuesto(cad::DxfTemplate& out_dxf_template) const;

    // --- Pestaña 1: Escalas y visibilidad de cargas en vista 3D (`ConfigVisualizacionCargas`) ---
    model::ConfiguracionVisualizacionCargas& config_visualizacion_cargas_mut() noexcept { return config_vis_; }
    const model::ConfiguracionVisualizacionCargas& config_visualizacion_cargas() const noexcept { return config_vis_; }

    FiltroTipoCargaVista3d& filtro_tipos_carga_mut() noexcept { return filtro_tipos_; }
    const FiltroTipoCargaVista3d& filtro_tipos_carga() const noexcept { return filtro_tipos_; }

    std::uint32_t hipotesis_activa_vista_id() const noexcept { return config_vis_.hipotesis_activa_vista_id; }
    bool seleccionar_hipotesis_vista_por_id(model::Obra& obra, std::uint32_t hipotesis_id) noexcept;
    bool seleccionar_hipotesis_vista_por_codigo(model::Obra& obra, std::string_view codigo) noexcept;
    std::uint32_t ciclar_siguiente_hipotesis_vista(model::Obra& obra) noexcept;

    void set_cargas_visibles_en_vista(model::Obra& obra, bool visibles) noexcept;
    void set_mostrar_valores_numericos(model::Obra& obra, bool mostrar) noexcept;
    void set_escalas_visuales_cargas(
        model::Obra& obra,
        double esc_puntuales,
        double esc_lineales,
        double esc_superficiales,
        double esc_termicas) noexcept;

    std::size_t contar_cargas_visibles_en_hipotesis_activa(const model::Obra& obra) const noexcept;

    const std::string& ultimo_mensaje() const noexcept { return ultimo_mensaje_; }

private:
    std::size_t active_tab_idx_{0};
    std::vector<EntradaPlantillaDxf3d> plantillas_;
    std::size_t selected_plantilla_idx_{0};
    std::uint32_t next_plantilla_id_{1};
    bool snap_plantilla_dxf_{true};

    model::ConfiguracionVisualizacionCargas config_vis_{};
    FiltroTipoCargaVista3d filtro_tipos_{};
    std::string ultimo_mensaje_;
};

/**
 * @brief Clasificación normativa de traslacionalidad y efectos de 2.º orden según el factor crítico
 * de pandeo global $\lambda_{cr}$ (Eurocódigo 3 EN 1993-1-1 Art. 5.2.1 / CTE DB SE-A Art. 5.3.1 — Fase 21 / A-060).
 */
struct ClasificacionEstabilidadSegundoOrden {
    double lambda_cr_minimo{0.0};
    bool requiere_analisis_segundo_orden{false}; ///< true si lambda_cr < 10.0
    bool inestabilidad_critica{false};           ///< true si lambda_cr < 3.0 (exige análisis no lineal exacto / rigidizar)
    double factor_amplificacion_sway_k_amp{1.0}; ///< 1 / (1 - 1 / lambda_cr) para 3 <= lambda_cr < 10
    std::string clasificacion_normativa;         ///< "Intraslacional (1.er Orden suficiente)" / "Traslacional (Requiere 2.º Orden)"
    std::string recomendacion_ingenieria;
};

/**
 * @brief Diálogo modal interactivo de Análisis de Estabilidad Global (Modos de Pandeo Lineal
 * $\lambda_{cr}$) y Análisis Sísmico Dinámico Modal Espectral
 * (`Calculo_CalcModal`, `Calculo_CalcPan`, `Calculo_sismo_dinamico`, `sismocal.dll`, `cyopensees.dll` /
 * `ActiveModalDialog::AnalisisModalYPandeoGlobal` — Fase 21 / A-060).
 */
class DialogoAnalisisModalYPandeoGlobal {
public:
    static constexpr int kWidthPx  = 940;
    static constexpr int kHeightPx = 620;

    void load_and_calculate(
        const model::Obra& obra,
        solver::SolverSummary& solver_results,
        std::size_t initial_tab = 0);

    std::size_t active_tab_index() const noexcept { return active_tab_idx_; }
    void set_active_tab_index(std::size_t tab) noexcept { active_tab_idx_ = tab % 2; }

    // --- Pestaña 0: Sismo dinámico modal espectral (`ResultadoAnalisisModal`) ---
    std::uint32_t num_modos_vibracion() const noexcept { return num_modos_vibracion_; }
    void set_num_modos_vibracion(std::uint32_t n) noexcept { num_modos_vibracion_ = std::clamp(n, 1u, 24u); }

    solver::MetodoCombinacionModal metodo_combinacion_modal() const noexcept { return metodo_combinacion_; }
    void set_metodo_combinacion_modal(solver::MetodoCombinacionModal m) noexcept { metodo_combinacion_ = m; }

    double amortiguamiento_xi() const noexcept { return amortiguamiento_xi_; }
    void set_amortiguamiento_xi(double xi) noexcept { amortiguamiento_xi_ = std::clamp(xi, 0.005, 0.30); }

    codes::ConfiguracionSismo& config_espectro_sismico_mut() noexcept { return config_sismo_; }
    const codes::ConfiguracionSismo& config_espectro_sismico() const noexcept { return config_sismo_; }
    const std::vector<codes::PuntoEspectroSismico>& curva_espectro_sd() const noexcept { return curva_espectro_; }

    const solver::ModalSpectralAnalysisResult& ejecutar_analisis_modal_espectral(
        const model::Obra& obra,
        solver::SolverSummary& solver_results);

    const solver::ModalSpectralAnalysisResult& resultado_modal() const noexcept { return resultado_modal_; }
    const std::vector<double>& masa_acumulada_x_por_modo() const noexcept { return masa_acum_x_pct_; }
    const std::vector<double>& masa_acumulada_y_por_modo() const noexcept { return masa_acum_y_pct_; }
    const std::vector<double>& masa_acumulada_z_por_modo() const noexcept { return masa_acum_z_pct_; }

    std::size_t selected_modo_vibracion_index() const noexcept { return selected_modo_vib_idx_; }
    void set_selected_modo_vibracion_index(std::size_t idx) noexcept;

    // --- Pestaña 1: Estabilidad global y pandeo lineal (`ResultadoPandeoGlobal`) ---
    std::uint32_t num_modos_pandeo() const noexcept { return num_modos_pandeo_; }
    void set_num_modos_pandeo(std::uint32_t n) noexcept { num_modos_pandeo_ = std::clamp(n, 1u, 12u); }

    std::uint32_t hipotesis_pandeo_id() const noexcept { return hipotesis_pandeo_id_; }
    void set_hipotesis_pandeo_id(std::uint32_t hid) noexcept { hipotesis_pandeo_id_ = std::max(1u, hid); }

    const solver::GlobalBucklingAnalysisResult& ejecutar_analisis_pandeo_global(
        const model::Obra& obra,
        solver::SolverSummary& solver_results);

    const solver::GlobalBucklingAnalysisResult& resultado_pandeo() const noexcept { return resultado_pandeo_; }
    const ClasificacionEstabilidadSegundoOrden& clasificacion_estabilidad() const noexcept {
        return clasificacion_estabilidad_;
    }

    std::size_t selected_modo_pandeo_index() const noexcept { return selected_modo_pan_idx_; }
    void set_selected_modo_pandeo_index(std::size_t idx) noexcept;

    // --- Activación directa en el visor 3D de la deformada del modo seleccionado ---
    cad::EscenaDeformada3d activar_deformada_modo_vibracion_en_visor_3d(
        const model::Obra& obra,
        const solver::SolverSummary& solver_results,
        cad::EscenaDeformada3d& out_scene,
        std::uint32_t modo_1based = 0);

    cad::EscenaDeformada3d activar_deformada_modo_pandeo_en_visor_3d(
        const model::Obra& obra,
        const solver::SolverSummary& solver_results,
        cad::EscenaDeformada3d& out_scene,
        std::uint32_t modo_1based = 0);

    static ClasificacionEstabilidadSegundoOrden clasificar_segun_lambda_cr(double lambda_cr) noexcept;

    const std::string& ultimo_mensaje() const noexcept { return ultimo_mensaje_; }

private:
    void rebuild_accumulated_masses();

    std::size_t active_tab_idx_{0};

    // Pestaña 0: Modal espectral
    std::uint32_t num_modos_vibracion_{6};
    solver::MetodoCombinacionModal metodo_combinacion_{solver::MetodoCombinacionModal::CQC};
    double amortiguamiento_xi_{0.05};
    codes::ConfiguracionSismo config_sismo_{};
    std::vector<codes::PuntoEspectroSismico> curva_espectro_;
    solver::ModalSpectralAnalysisResult resultado_modal_{};
    std::vector<double> masa_acum_x_pct_;
    std::vector<double> masa_acum_y_pct_;
    std::vector<double> masa_acum_z_pct_;
    std::size_t selected_modo_vib_idx_{0};

    // Pestaña 1: Pandeo global
    std::uint32_t num_modos_pandeo_{4};
    std::uint32_t hipotesis_pandeo_id_{1};
    solver::GlobalBucklingAnalysisResult resultado_pandeo_{};
    ClasificacionEstabilidadSegundoOrden clasificacion_estabilidad_{};
    std::size_t selected_modo_pan_idx_{0};

    std::string ultimo_mensaje_;
};

// ============================================================================
// FASE 22 (A-061, A-062, A-063 / P-23.1, P-23.2, P-23.3 / T-046, T-047, T-048):
//   - A-061: Diálogo Modal Interactivo de Combinaciones No Lineales (P-Delta,
//            Tirantes/Levantamiento de Apoyos), Grupos de Análisis de Pandeo y
//            Asignación Automática de Coeficientes beta (`combsanl.dll`, `elements.dll`)
//   - A-062: Diálogo Modal Interactivo del Visor Global de Incidencias/Errores de
//            Cálculo y Dimensionamiento de Empresillado en Perfiles Compuestos
//            (`gestcomp.dll`, `piezamet.dll`)
//   - A-063: Diálogo Modal Interactivo de Opciones/Agrupación/Búsqueda de Uniones y
//            Editor Avanzado de Encepados sobre Pilotes/Micropilotes y Vigas Centradoras
//            (`uniones.dll`, `compencep.dll`, `encepado.dll`, `pilotes.dll`, `micropilotes.dll`, `vigacim.dll`)
// ============================================================================

/**
 * @brief Combinación seleccionada para Análisis No Lineal y efectos de 2.º orden P-Delta
 * (`combsanl.dll`: `cnlcombs_panel`, `cnldatcalc_*` — Fase 22 / A-061).
 */
struct EntradaCombinacionNoLineal {
    std::uint32_t id{1};
    std::string nombre_formula;
    codes::SituacionProyecto situacion{codes::SituacionProyecto::ELU_PersistenteTransitoria};
    std::vector<std::pair<std::uint32_t, double>> factores_hipotesis;
    bool activa_para_calculo{true};
    bool incluir_efectos_pdelta{true};
    bool incluir_tirantes_y_levantamiento{true};
};

/**
 * @brief Fila de resultados de convergencia, índice de estabilidad global $\gamma_z$ y estado
 * de tirantes/puntales/apoyos con levantamiento por combinación no lineal (`cyopensees.dll` — Fase 22 / A-061).
 */
struct FilaResultadoCombinacionANL {
    std::uint32_t combinacion_id{1};
    std::string nombre_combinacion;
    bool converged_pdelta{false};
    std::uint32_t iteraciones_pdelta{0};
    double indice_estabilidad_gamma_z{1.0};
    double factor_amplificacion_pdelta{1.0};
    bool requiere_segundo_orden{false};
    bool estructura_inestable{false};

    bool converged_no_lineal{false};
    std::uint32_t iteraciones_no_lineal{0};
    std::vector<std::uint32_t> tirantes_desactivados_por_compresion;
    std::vector<std::uint32_t> puntales_desactivados_por_traccion;
    std::vector<std::uint32_t> apoyos_levantados_sin_contacto;
    double desplazamiento_maximo_mm{0.0};
};

/**
 * @brief Grupo de análisis de pandeo y subconjunto de barras analizadas
 * (`Calculo_GruAnPan`, `Calculo_CombsPanL`, `cyosgruanpan_crea_modelo_completo`, `cnlcombs_panel_pandeo` — Fase 22 / A-061).
 */
struct GrupoAnalisisPandeo {
    std::uint32_t id{1};
    std::string nombre{"Grupo Pandeo Modelo Completo"};
    bool incluye_modelo_completo{true};
    std::vector<std::uint32_t> barra_ids;
    std::vector<std::uint32_t> combinacion_ids_activas;
    std::uint32_t num_modos_pandeo{4};
    bool calculado{false};
    double lambda_cr_minimo{0.0};
    bool exige_segundo_orden_ec3{false};
};

/**
 * @brief Fila comparativa de coeficientes de pandeo $\beta_{\text{actual}}$ frente a
 * $\beta_{\text{Julian-Lawrence / Wood}}$ (`elements.dll`: `vpandeo_beta_traslacional`,
 * `vpandeo_beta_intraslacional` — Fase 22 / A-061).
 */
struct FilaComparativaBetaBarra {
    std::uint32_t barra_id{0};
    std::string referencia_barra;
    std::string perfil;
    double longitud_m{0.0};
    bool es_tirante{false};
    double k1_xy{0.5};
    double k2_xy{0.5};
    double k1_xz{0.5};
    double k2_xz{0.5};
    double beta_xy_actual{1.0};
    double beta_xz_actual{1.0};
    double beta_xy_wood_propuesto{1.0};
    double beta_xz_wood_propuesto{1.0};
    double lk_xy_propuesto_m{0.0};
    double lk_xz_propuesto_m{0.0};
};

/**
 * @brief Diálogo modal interactivo de Combinaciones No Lineales ($P-\Delta$, Tirantes/Levantamiento
 * de Apoyos), Grupos de Análisis de Pandeo y Asignación Automática de Coeficientes $\beta$
 * (`Calculo_CombsANL`, `Calculo_GruAnPan`, `Calculo_CombsPanL`, `Calculo_AsignaCoefsPan`,
 * `combsanl.dll`, `cyopensees.dll`, `elements.dll` /
 * `ActiveModalDialog::AnalisisNoLinealYPandeoBarras` — Fase 22 / A-061).
 */
class DialogoAnalisisNoLinealYPandeoBarras {
public:
    static constexpr int kWidthPx  = 940;
    static constexpr int kHeightPx = 620;

    void load_from_obra(
        const model::Obra& obra,
        solver::SolverSummary& solver_results,
        std::size_t initial_tab = 0,
        std::vector<std::uint32_t> selected_bar_ids = {});

    std::size_t active_tab_index() const noexcept { return active_tab_idx_; }
    void set_active_tab_index(std::size_t tab) noexcept { active_tab_idx_ = tab % 3; }

    // --- Pestaña 0: Combinaciones no lineales y efectos de 2.º orden (P-Delta + Tirantes/Apoyos) ---
    const std::vector<EntradaCombinacionNoLineal>& combinaciones_no_lineales() const noexcept {
        return combinaciones_anl_;
    }
    std::size_t selected_combinacion_index() const noexcept { return selected_comb_idx_; }
    void set_selected_combinacion_index(std::size_t idx) noexcept;

    bool set_combinacion_activa(std::size_t idx, bool activa) noexcept;
    void toggle_combinacion_activa(std::size_t idx) noexcept;
    void activar_todas_las_combinaciones(bool activas) noexcept;

    std::uint32_t max_iteraciones_anl() const noexcept { return max_iteraciones_anl_; }
    void set_max_iteraciones_anl(std::uint32_t max_it) noexcept {
        max_iteraciones_anl_ = std::clamp(max_it, 2u, 100u);
    }

    double tolerancia_relativa_anl() const noexcept { return tolerancia_rel_anl_; }
    void set_tolerancia_relativa_anl(double tol) noexcept {
        tolerancia_rel_anl_ = std::clamp(tol, 1.0e-8, 1.0e-1);
    }

    solver::MetodoCalculoTirantes metodo_calculo_tirantes() const noexcept { return metodo_tirantes_; }
    void set_metodo_calculo_tirantes(solver::MetodoCalculoTirantes m) noexcept { metodo_tirantes_ = m; }

    const std::vector<FilaResultadoCombinacionANL>& ejecutar_calculo_no_lineal_en_vivo(
        const model::Obra& obra,
        solver::SolverSummary& solver_results);

    const std::vector<FilaResultadoCombinacionANL>& resultados_anl() const noexcept {
        return resultados_anl_;
    }
    double gamma_z_maximo_obtenido() const noexcept { return gamma_z_maximo_; }

    // --- Pestaña 1: Grupos y combinaciones de análisis de pandeo (`Calculo_GruAnPan`, `Calculo_CombsPanL`) ---
    const std::vector<GrupoAnalisisPandeo>& grupos_pandeo() const noexcept { return grupos_pandeo_; }
    std::size_t selected_grupo_pandeo_index() const noexcept { return selected_grupo_idx_; }
    void set_selected_grupo_pandeo_index(std::size_t idx) noexcept;

    std::uint32_t crear_grupo_analisis_pandeo(
        const model::Obra& obra,
        std::string_view nombre,
        const std::vector<std::uint32_t>& subconjunto_barras = {},
        std::uint32_t num_modos = 4);
    bool editar_subconjunto_barras_grupo(
        std::uint32_t grupo_id,
        const std::vector<std::uint32_t>& nuevas_barras,
        bool modelo_completo = false);
    bool eliminar_grupo_pandeo_por_id(std::uint32_t grupo_id);
    bool eliminar_grupo_pandeo_seleccionado();

    double ejecutar_pandeo_grupo_seleccionado(
        const model::Obra& obra,
        solver::SolverSummary& solver_results);

    // --- Pestaña 2: Asignación automática de coeficientes beta (`vpandeo_beta_traslacional`, `vpandeo_beta_intraslacional`) ---
    bool estructura_traslacional_xy() const noexcept { return traslacional_xy_; }
    void set_estructura_traslacional_xy(const model::Obra& obra, bool traslacional);

    bool estructura_traslacional_xz() const noexcept { return traslacional_xz_; }
    void set_estructura_traslacional_xz(const model::Obra& obra, bool traslacional);

    bool aplicar_solo_a_seleccion() const noexcept { return aplicar_solo_seleccion_; }
    void set_aplicar_solo_a_seleccion(bool solo_sel) noexcept { aplicar_solo_seleccion_ = solo_sel; }

    const std::vector<std::uint32_t>& barras_seleccionadas_ids() const noexcept { return selected_bar_ids_; }
    void set_barras_seleccionadas_ids(std::vector<std::uint32_t> ids) { selected_bar_ids_ = std::move(ids); }

    static double calcular_vpandeo_beta_intraslacional_cype(double k1, double k2) noexcept;
    static double calcular_vpandeo_beta_traslacional_cype(double k1, double k2) noexcept;

    void recalcular_tabla_comparativa_betas(const model::Obra& obra);
    const std::vector<FilaComparativaBetaBarra>& tabla_comparativa_betas() const noexcept {
        return tabla_betas_;
    }

    std::size_t aplicar_coeficientes_beta_a_obra(
        model::Obra& obra,
        bool forzar_solo_seleccion = false);

    const std::string& ultimo_mensaje() const noexcept { return ultimo_mensaje_; }

private:
    void sync_nonlinear_combinations_from_obra(const model::Obra& obra);

    std::size_t active_tab_idx_{0};
    std::vector<std::uint32_t> selected_bar_ids_;

    // Pestaña 0: Combinaciones no lineales
    std::vector<EntradaCombinacionNoLineal> combinaciones_anl_;
    std::size_t selected_comb_idx_{0};
    std::uint32_t max_iteraciones_anl_{15};
    double tolerancia_rel_anl_{1.0e-4};
    solver::MetodoCalculoTirantes metodo_tirantes_{solver::MetodoCalculoTirantes::MetodoGeneralIterativoOpenSees};
    std::vector<FilaResultadoCombinacionANL> resultados_anl_;
    double gamma_z_maximo_{1.0};

    // Pestaña 1: Grupos de análisis de pandeo
    std::vector<GrupoAnalisisPandeo> grupos_pandeo_;
    std::size_t selected_grupo_idx_{0};
    std::uint32_t next_grupo_id_{1};

    // Pestaña 2: Coeficientes beta Wood / Julian-Lawrence
    bool traslacional_xy_{false};
    bool traslacional_xz_{true};
    bool aplicar_solo_seleccion_{false};
    std::vector<FilaComparativaBetaBarra> tabla_betas_;

    std::string ultimo_mensaje_;
};

// ============================================================================
// A-062 (`P-23.2` / `T-047`): Diálogo Modal Interactivo del Visor Global de
// Incidencias/Errores de Cálculo y Dimensionamiento de Empresillado en Perfiles
// Compuestos (`Calculo_mostrar_errores`, `Calculo_MostrarErrores`,
// `uaut_consultar_incidencias`, `Calculo_Empresillado`, `gestcomp.dll`, `piezamet.dll`)
// ============================================================================

enum class SubsistemaIncidenciaCalculo : std::uint8_t {
    Todos = 0,
    BarrasEluElsFuego = 1,
    PilaresYVigasHormigon = 2,
    UnionesYPlacasAnclaje = 3,
    Cimentacion = 4
};

enum class SeveridadIncidenciaCalculo : std::uint8_t {
    Todas = 0,
    ErrorNoCumple = 1,
    Aviso = 2,
    Informacion = 3
};

struct EntradaIncidenciaGlobal {
    std::uint32_t id{1};
    SubsistemaIncidenciaCalculo subsistema{SubsistemaIncidenciaCalculo::BarrasEluElsFuego};
    SeveridadIncidenciaCalculo severidad{SeveridadIncidenciaCalculo::ErrorNoCumple};
    cad::EntityKind kind_entidad{cad::EntityKind::Barra};
    std::uint32_t elemento_id{0};
    std::string referencia_elemento;
    std::string articulo_o_criterio;
    double aprovechamiento_pct{0.0};
    std::string descripcion_detallada;
    core::Vec3d punto_enfoque_3d{0.0, 0.0, 0.0};
};

/**
 * @brief Resultado normativo CTE DB SE-A Art. 6.3.2.5 / EN 1993-1-1 Art. 6.4.3 de comprobación
 * y dimensionamiento de empresillado en barras metálicas compuestas (`piezamet.dll`:
 * `pzmetcal_parametros_calculo_presillas`, `pzmetcal_separacion_entre_presillas` — Fase 22 / A-062).
 */
struct ResultadoComprobacionEmpresillado {
    std::uint32_t barra_id{0};
    std::string referencia_barra;
    std::string perfil_cordon;
    double longitud_barra_m{0.0};
    bool es_perfil_compuesto_empresillable{true};

    std::uint32_t num_planos_presillas{2};
    std::uint32_t num_tramos_m{4};                ///< m >= 3 tramos
    std::uint32_t num_presillas_por_cara{5};      ///< m + 1 >= 4 presillas por plano
    std::uint32_t num_presillas_totales{10};
    double paso_entre_presillas_a_m{1.0};         ///< a = L / m (m)
    double separacion_entre_perfiles_mm{80.0};
    double distancia_ejes_cordones_h0_mm{160.0};

    // Dimensiones de cada presilla (bp x hp x tp en mm) y soldadura (aw en mm)
    double ancho_presilla_bp_mm{180.0};           ///< Dimensión transversal al eje de la pieza (>= h0 + solapes)
    double alto_presilla_hp_mm{140.0};            ///< Dimensión paralela al eje de la pieza (hp >= 0.75 * h0)
    double espesor_presilla_tp_mm{8.0};
    double garganta_soldadura_aw_mm{5.0};

    // Esbeltez mecánica de un cordón aislado y rigidez a cortante Sv
    double esbeltez_local_cordon_a_imin{0.0};     ///< a / i_min <= 50 (CTE DB SE-A / EC3)
    double limite_esbeltez_cordon{50.0};
    bool cumple_esbeltez_cordon{true};

    double rigidez_cortante_sv_kn{0.0};
    bool cumple_rigidez_minima_presillas{true};   ///< n * Ip / h0 >= 10 * Ich / a

    // Esfuerzos solicitantes y resistentes sobre presilla y soldadura
    double axil_compresion_ned_kn{0.0};
    double cortante_calculo_equivalente_ved_kn{0.0};
    double cortante_presilla_vbp_kn{0.0};
    double momento_presilla_mbp_knm{0.0};
    double tension_combinada_presilla_ed_mpa{0.0};
    double tension_admisible_presilla_fyd_mpa{275.0};
    double aprovechamiento_chapa_presilla_pct{0.0};

    double tension_equivalente_soldadura_ed_mpa{0.0};
    double tension_resistente_soldadura_rd_mpa{220.0};
    double aprovechamiento_soldadura_pct{0.0};

    double aprovechamiento_max_pct{0.0};
    bool cumple_global{true};
    std::string listado_justificado;
};

/**
 * @brief Diálogo modal interactivo del Visor Global de Incidencias/Errores de Cálculo y
 * Dimensionamiento de Empresillado en Perfiles Compuestos
 * (`Calculo_mostrar_errores`, `Calculo_MostrarErrores`, `uaut_consultar_incidencias`,
 * `Calculo_Empresillado`, `gestcomp.dll`, `piezamet.dll` /
 * `ActiveModalDialog::VisorIncidenciasYEmpresillado` — Fase 22 / A-062).
 */
class DialogoVisorIncidenciasYEmpresillado {
public:
    static constexpr int kWidthPx  = 950;
    static constexpr int kHeightPx = 630;

    void load_and_evaluate(
        model::Obra& obra,
        solver::SolverSummary& solver_results,
        codes::ResumenComprobacionObra& design_summary,
        const std::vector<connections::PlacaAnclaje3d>& baseplates,
        const std::vector<connections::UnionEstructural3d>& connections,
        const foundation::ModeloCompletoCimentacion& foundation_model,
        std::size_t initial_tab = 0,
        SubsistemaIncidenciaCalculo initial_filter = SubsistemaIncidenciaCalculo::Todos,
        std::uint32_t target_barra_id = 0);

    std::size_t active_tab_index() const noexcept { return active_tab_idx_; }
    void set_active_tab_index(std::size_t tab) noexcept { active_tab_idx_ = tab % 2; }

    // --- Pestaña 0: Visor global de incidencias, errores y avisos ---
    void recopilar_incidencias_globales(
        model::Obra& obra,
        const solver::SolverSummary& solver_results,
        const codes::ResumenComprobacionObra& design_summary,
        const std::vector<connections::PlacaAnclaje3d>& baseplates,
        const std::vector<connections::UnionEstructural3d>& connections,
        const foundation::ModeloCompletoCimentacion& foundation_model);

    SubsistemaIncidenciaCalculo filtro_subsistema() const noexcept { return filtro_subsistema_; }
    void set_filtro_subsistema(SubsistemaIncidenciaCalculo f) noexcept;

    SeveridadIncidenciaCalculo filtro_severidad() const noexcept { return filtro_severidad_; }
    void set_filtro_severidad(SeveridadIncidenciaCalculo s) noexcept;

    const std::vector<EntradaIncidenciaGlobal>& todas_las_incidencias() const noexcept {
        return todas_incidencias_;
    }
    std::vector<EntradaIncidenciaGlobal> incidencias_filtradas() const;

    std::size_t selected_incidencia_index() const noexcept { return selected_inc_idx_; }
    void set_selected_incidencia_index(std::size_t idx) noexcept;
    std::optional<EntradaIncidenciaGlobal> incidencia_seleccionada() const;

    std::size_t total_errores_no_cumple() const noexcept;
    std::size_t total_avisos() const noexcept;
    std::string generar_informe_texto_incidencias(const model::Obra& obra) const;

    // Resaltado y enfoque directo en el visor 3D del elemento seleccionado
    bool enfocar_incidencia_en_visor_3d(
        std::vector<cad::PickHit>& out_selected_entities,
        cad::MdiViewManager& mdi_manager) const;

    // Redimensionamiento óptimo automático de todos los elementos con fallo
    std::size_t redimensionar_elementos_con_fallo(
        model::Obra& obra,
        solver::SolverSummary& solver_results,
        codes::ResumenComprobacionObra& design_summary,
        std::vector<connections::PlacaAnclaje3d>& baseplates,
        std::vector<connections::UnionEstructural3d>& connections,
        foundation::ModeloCompletoCimentacion& foundation_model);

    // --- Pestaña 1: Comprobación y dimensionamiento de empresillado (`Calculo_Empresillado`, `piezamet.dll`) ---
    std::uint32_t barra_empresillado_id() const noexcept { return barra_emp_id_; }
    bool seleccionar_barra_empresillado(
        const model::Obra& obra,
        const solver::SolverSummary& solver_results,
        std::uint32_t barra_id);

    double separacion_perfiles_mm() const noexcept { return sep_perfiles_mm_; }
    void set_separacion_perfiles_mm(double s_mm) noexcept { sep_perfiles_mm_ = std::clamp(s_mm, 0.0, 600.0); }

    std::uint32_t num_tramos_presillas() const noexcept { return num_tramos_m_; }
    void set_num_tramos_presillas(std::uint32_t m) noexcept { num_tramos_m_ = std::clamp(m, 3u, 40u); }

    double dimensiones_presilla_bp_mm() const noexcept { return bp_mm_; }
    double dimensiones_presilla_hp_mm() const noexcept { return hp_mm_; }
    double dimensiones_presilla_tp_mm() const noexcept { return tp_mm_; }
    void set_dimensiones_presilla_mm(double bp_mm, double hp_mm, double tp_mm) noexcept;

    double garganta_soldadura_presilla_mm() const noexcept { return aw_mm_; }
    void set_garganta_soldadura_presilla_mm(double aw_mm) noexcept { aw_mm_ = std::clamp(aw_mm, 3.0, 20.0); }

    const ResultadoComprobacionEmpresillado& comprobar_empresillado_en_vivo(
        const model::Obra& obra,
        const solver::SolverSummary& solver_results);

    const ResultadoComprobacionEmpresillado& dimensionar_empresillado_optimo(
        const model::Obra& obra,
        const solver::SolverSummary& solver_results);

    bool aplicar_empresillado_a_obra(model::Obra& obra) const;

    const ResultadoComprobacionEmpresillado& resultado_empresillado() const noexcept {
        return resultado_empresillado_;
    }

    static std::string_view nombre_subsistema(SubsistemaIncidenciaCalculo s) noexcept;
    static std::string_view nombre_severidad(SeveridadIncidenciaCalculo s) noexcept;

    const std::string& ultimo_mensaje() const noexcept { return ultimo_mensaje_; }

private:
    std::size_t active_tab_idx_{0};

    // Pestaña 0: Incidencias globales
    SubsistemaIncidenciaCalculo filtro_subsistema_{SubsistemaIncidenciaCalculo::Todos};
    SeveridadIncidenciaCalculo filtro_severidad_{SeveridadIncidenciaCalculo::Todas};
    std::vector<EntradaIncidenciaGlobal> todas_incidencias_;
    std::size_t selected_inc_idx_{0};

    // Pestaña 1: Empresillado
    std::uint32_t barra_emp_id_{0};
    double sep_perfiles_mm_{80.0};
    std::uint32_t num_tramos_m_{5};
    double bp_mm_{180.0};
    double hp_mm_{140.0};
    double tp_mm_{8.0};
    double aw_mm_{5.0};
    ResultadoComprobacionEmpresillado resultado_empresillado_{};

    std::string ultimo_mensaje_;
};

// ============================================================================
// A-063 (`P-23.3` / `T-048`): Diálogo Modal Interactivo de Opciones/Agrupación/
// Búsqueda de Uniones (`uaut_opcs_calculo`, `ued_agrupar`, `ued_Buscar`) y Editor
// Avanzado de Encepados sobre Pilotes/Micropilotes y Vigas Centradoras
// (`uniones.dll`, `compencep.dll`, `encepado.dll`, `pilotes.dll`, `micropilotes.dll`, `vigacim.dll`)
// ============================================================================

/**
 * @brief Opciones generales de cálculo y dimensionamiento de uniones soldadas y atornilladas
 * (`uniones.dll`: `unopcun_panel`, `unopcun_crea_por_defecto`, `untabla_clases_acero_tornillos_ordinarios` — Fase 22 / A-063).
 */
struct OpcionesCalculoUnionesObra {
    bool preferir_uniones_atornilladas{true};
    connections::ClaseAceroTornillo clase_tornillos_ordinarios{connections::ClaseAceroTornillo::Clase_8_8};
    std::string diametro_defecto_ordinarios{"M20"};
    bool emplear_tornillos_pretensados{false};
    connections::ClaseAceroTornillo clase_tornillos_pretensados{connections::ClaseAceroTornillo::Clase_10_9};
    std::string diametro_defecto_pretensados{"M20"};
    connections::ClaseSuperficieRozamiento superficie_rozamiento{connections::ClaseSuperficieRozamiento::ClaseA_Granallado_Mu050};

    std::string acero_chapas_y_rigidizadores{"S275"};
    bool disponer_rigidizadores_alma_pilar{true};
    bool disponer_cartelas_en_alero_y_cumbrera{true};
    double garganta_minima_soldadura_mm{4.0};
    bool penetracion_completa_en_alas_traccionadas{false};

    bool transferir_automaticamente_rigideces_sj_al_modelo{true};
    double tolerancia_diferencia_rigidez_sj_pct{20.0};
};

struct ResumenGrupoUnionTipologia {
    std::uint32_t grupo_id{1};
    connections::TipologiaUnionEstructural tipologia{connections::TipologiaUnionEstructural::PilarVigaChapaFrontalAtornillada};
    std::string nombre_tipologia;
    std::vector<std::uint32_t> union_ids;
    std::vector<std::uint32_t> nudo_ids;
    double aprovechamiento_max_grupo_pct{0.0};
    bool cumple_grupo{true};
};

/**
 * @brief Diálogo modal interactivo de Opciones/Agrupación/Búsqueda de Uniones
 * (`uaut_opcs_calculo`, `ued_agrupar`, `ued_Buscar`) y Editor Avanzado de Encepados
 * sobre Pilotes/Micropilotes y Vigas Centradoras/de Atado
 * (`uniones.dll`, `compencep.dll`, `encepado.dll`, `pilotes.dll`, `micropilotes.dll`, `vigacim.dll` /
 * `ActiveModalDialog::OpcionesUnionesYEncepadosPilotes` — Fase 22 / A-063).
 */
class DialogoOpcionesUnionesYEncepadosPilotes {
public:
    static constexpr int kWidthPx  = 960;
    static constexpr int kHeightPx = 640;

    void load_from_models(
        model::Obra& obra,
        const solver::SolverSummary& solver_results,
        std::vector<connections::UnionEstructural3d>& connections,
        foundation::ModeloCompletoCimentacion& foundation_model,
        std::size_t initial_tab = 0,
        std::uint32_t target_encepado_id = 0);

    std::size_t active_tab_index() const noexcept { return active_tab_idx_; }
    void set_active_tab_index(std::size_t tab) noexcept { active_tab_idx_ = tab % 2; }

    // --- Pestaña 0: Opciones de cálculo, agrupación por tipología y buscador de uniones ---
    OpcionesCalculoUnionesObra& opciones_uniones_mut() noexcept { return opciones_uniones_; }
    const OpcionesCalculoUnionesObra& opciones_uniones() const noexcept { return opciones_uniones_; }

    std::size_t regenerar_y_aplicar_opciones_uniones(
        model::Obra& obra,
        const solver::SolverSummary& solver_results,
        std::vector<connections::UnionEstructural3d>& connections);

    std::size_t agrupar_uniones_por_tipologia(std::vector<connections::UnionEstructural3d>& connections);
    void desagrupar_todas_las_uniones(std::vector<connections::UnionEstructural3d>& connections);

    const std::vector<ResumenGrupoUnionTipologia>& resumen_grupos_uniones() const noexcept {
        return grupos_uniones_;
    }

    const std::string& texto_busqueda_uniones() const noexcept { return filtro_texto_uniones_; }
    void set_texto_busqueda_uniones(std::string q) { filtro_texto_uniones_ = std::move(q); selected_union_res_idx_ = 0; }

    bool filtrar_solo_no_cumplen() const noexcept { return solo_uniones_con_fallo_; }
    void set_filtrar_solo_no_cumplen(bool v) noexcept { solo_uniones_con_fallo_ = v; selected_union_res_idx_ = 0; }

    bool filtro_tipologia_activo() const noexcept { return filtro_tipologia_activo_; }
    connections::TipologiaUnionEstructural tipologia_buscada() const noexcept { return tipologia_buscada_; }
    void set_filtro_tipologia(
        bool activar,
        connections::TipologiaUnionEstructural tip = connections::TipologiaUnionEstructural::PilarVigaChapaFrontalAtornillada) noexcept;

    std::vector<connections::UnionEstructural3d> buscar_uniones(
        const std::vector<connections::UnionEstructural3d>& connections) const;

    std::size_t selected_union_busqueda_index() const noexcept { return selected_union_res_idx_; }
    void set_selected_union_busqueda_index(std::size_t idx) noexcept { selected_union_res_idx_ = idx; }

    static std::string_view nombre_tipologia_union(connections::TipologiaUnionEstructural tip) noexcept;
    static std::string_view nombre_clase_tornillo(connections::ClaseAceroTornillo c) noexcept;

    // --- Pestaña 1: Editor avanzado de encepados sobre 1..9 pilotes/micropilotes y vigas centradoras/de atado ---
    std::size_t encepado_activo_index() const noexcept { return encepado_idx_; }
    void seleccionar_encepado_index(
        const model::Obra& obra,
        const foundation::ModeloCompletoCimentacion& foundation_model,
        std::size_t idx);

    std::uint32_t crear_nuevo_encepado_en_arranque(
        const model::Obra& obra,
        const solver::SolverSummary& solver_results,
        foundation::ModeloCompletoCimentacion& foundation_model,
        std::uint32_t nudo_arranque_id = 0,
        std::uint32_t num_pilotes = 4,
        bool usar_micropilotes = false);

    foundation::EncepadoCimentacion& encepado_borrador_mut() noexcept { return encepado_draft_; }
    const foundation::EncepadoCimentacion& encepado_borrador() const noexcept { return encepado_draft_; }
    const foundation::ResultadoComprobacionEncepado& resultado_encepado() const noexcept {
        return resultado_encepado_;
    }

    void configurar_grupo_pilotes_o_micropilotes(
        const model::Obra& obra,
        std::uint32_t num_pilotes_1_a_9,
        foundation::FormaPilote forma = foundation::FormaPilote::CircularInSitu,
        double diametro_o_lado_m = 0.45,
        double separacion_ejes_m = 1.35,
        double capacidad_portante_pers_kn = 650.0,
        double espesor_camisa_mm = 0.0);

    void set_dimensiones_encepado_m(
        const model::Obra& obra,
        double ancho_x_m,
        double ancho_y_m,
        double canto_m,
        double vuelo_borde_m = 0.25);

    void set_armado_encepado(
        const model::Obra& obra,
        std::uint32_t num_barras_tirante_ppal,
        double diametro_tirante_mm,
        std::uint32_t num_barras_sup,
        double diametro_sup_mm,
        double diametro_cercos_mm,
        double separacion_cercos_m,
        std::uint32_t num_ramas_cercos = 2);

    const foundation::ResultadoComprobacionEncepado& comprobar_encepado_en_vivo(
        const model::Obra& obra);
    const foundation::ResultadoComprobacionEncepado& dimensionar_encepado_en_vivo(
        const model::Obra& obra);

    // Vigas centradoras y de atado asociadas al encepado (`vigacim.dll`)
    foundation::VigaCimentacion& viga_asociada_mut() noexcept { return viga_draft_; }
    const foundation::VigaCimentacion& viga_asociada() const noexcept { return viga_draft_; }
    const foundation::ResultadoComprobacionVigaCimentacion& resultado_viga_asociada() const noexcept {
        return resultado_viga_;
    }

    void configurar_viga_centradora_o_atado(
        const model::Obra& obra,
        bool es_centradora,
        double ancho_b_m,
        double canto_h_m,
        std::uint32_t n_sup,
        double d_sup_mm,
        std::uint32_t n_inf,
        double d_inf_mm,
        double d_est_mm = 8.0,
        double sep_est_m = 0.20);

    const foundation::ResultadoComprobacionVigaCimentacion& dimensionar_viga_asociada_en_vivo(
        const model::Obra& obra);

    bool apply_to_models(
        model::Obra& obra,
        const solver::SolverSummary& solver_results,
        std::vector<connections::UnionEstructural3d>& connections,
        foundation::ModeloCompletoCimentacion& foundation_model);

    const std::string& ultimo_mensaje() const noexcept { return ultimo_mensaje_; }

private:
    void rebuild_union_group_summary(const std::vector<connections::UnionEstructural3d>& connections);
    void ensure_default_encepado_and_beam(
        const model::Obra& obra,
        const solver::SolverSummary& solver_results,
        foundation::ModeloCompletoCimentacion& foundation_model);

    std::size_t active_tab_idx_{0};

    // Pestaña 0: Opciones, agrupación y búsqueda de uniones
    OpcionesCalculoUnionesObra opciones_uniones_{};
    std::vector<ResumenGrupoUnionTipologia> grupos_uniones_;
    std::string filtro_texto_uniones_;
    bool solo_uniones_con_fallo_{false};
    bool filtro_tipologia_activo_{false};
    connections::TipologiaUnionEstructural tipologia_buscada_{connections::TipologiaUnionEstructural::PilarVigaChapaFrontalAtornillada};
    std::size_t selected_union_res_idx_{0};

    // Pestaña 1: Editor avanzado de encepados y vigas centradoras/atado
    std::size_t encepado_idx_{0};
    foundation::ArranqueCimentacion arranque_activo_{};
    foundation::ArranqueCimentacion arranque_opuesto_{};
    foundation::OpcionesCalculoCimentacion opciones_cim_{};
    foundation::EncepadoCimentacion encepado_draft_{};
    foundation::ResultadoComprobacionEncepado resultado_encepado_{};
    foundation::VigaCimentacion viga_draft_{};
    foundation::ResultadoComprobacionVigaCimentacion resultado_viga_{};

    std::string ultimo_mensaje_;
};

/**
 * @brief Fase 23 (A-065 / P-24.2 / T-050): Diálogo Modal Interactivo del Asistente Global de Cargas de Viento 3D
 *        y Efectos Orográficos Direccionales (`veviento.dll`, `compviento.dll`, `vientoorog.dll`, `ec1.dll`, `frnv.dll`, `asce.dll`).
 */
class DialogoGeneradorViento3dYOrografia {
public:
    DialogoGeneradorViento3dYOrografia() = default;

    void load_from_obra(const model::Obra& obra, std::size_t initial_tab = 0);

    std::size_t active_tab_index() const noexcept { return active_tab_idx_; }
    void set_active_tab_index(std::size_t idx) noexcept { active_tab_idx_ = idx % 3; }

    codes::ConfiguracionVientoGlobal3d& config_mut() noexcept { return cfg_; }
    const codes::ConfiguracionVientoGlobal3d& config() const noexcept { return cfg_; }

    codes::RumboVientoCardinal rumbo_seleccionado() const noexcept { return rumbo_sel_; }
    void set_rumbo_seleccionado(codes::RumboVientoCardinal r) noexcept { rumbo_sel_ = r; }

    codes::PerfilOrograficoDireccional& perfil_orografico_activo_mut() noexcept {
        return cfg_.orografia_por_rumbo[static_cast<std::size_t>(rumbo_sel_)];
    }
    const codes::PerfilOrograficoDireccional& perfil_orografico_activo() const noexcept {
        return cfg_.orografia_por_rumbo[static_cast<std::size_t>(rumbo_sel_)];
    }

    void ciclar_norma(const model::Obra& obra);
    void ciclar_aspereza(const model::Obra& obra);
    void ciclar_modo_cerramiento(const model::Obra& obra);
    void ciclar_tipologia_cubierta(const model::Obra& obra);
    void ciclar_amortiguamiento(const model::Obra& obra);
    void ciclar_tipo_orografia_rumbo_activo(const model::Obra& obra);
    void copiar_orografia_a_todos_los_rumbos(const model::Obra& obra);

    void actualizar_previsualizacion(const model::Obra& obra);
    bool apply_to_obra(model::Obra& obra);

    const codes::ResumenGeneracionViento3d& resumen_actual() const noexcept { return resumen_; }
    const std::vector<codes::PuntoPerfilPresionViento>& curva_presiones_rumbo_activo() const noexcept { return curva_qp_; }
    std::string generar_listado_justificativo(const model::Obra& obra) const;
    const std::string& ultimo_mensaje() const noexcept { return ultimo_mensaje_; }

private:
    std::size_t active_tab_idx_{0};
    codes::ConfiguracionVientoGlobal3d cfg_{};
    codes::RumboVientoCardinal rumbo_sel_{codes::RumboVientoCardinal::MasX_0deg};
    codes::ResumenGeneracionViento3d resumen_{};
    std::vector<codes::PuntoPerfilPresionViento> curva_qp_;
    std::string ultimo_mensaje_;
};

/**
 * @brief Fase 23 (A-066 / P-24.3 / T-051): Diálogo Modal Interactivo del Asistente Global de Cargas de Nieve 3D,
 *        Acumulaciones / Ventisqueros, Manguito de Hielo, Lluvia y Base Geográfica Municipal (`ec1.dll`, `ctesebas.dll`, `asce.dll`, `pobesp.dll`, `bpzonmap.dll`).
 */
class DialogoGeneradorNieveHieloMunicipio3d {
public:
    DialogoGeneradorNieveHieloMunicipio3d() = default;

    void load_from_obra(const model::Obra& obra, std::size_t initial_tab = 0);

    std::size_t active_tab_index() const noexcept { return active_tab_idx_; }
    void set_active_tab_index(std::size_t idx) noexcept { active_tab_idx_ = idx % 3; }

    codes::ConfiguracionNieveHieloGlobal3d& config_mut() noexcept { return cfg_; }
    const codes::ConfiguracionNieveHieloGlobal3d& config() const noexcept { return cfg_; }

    const std::vector<codes::RegistroTerminoMunicipal>& municipios_pais_activo() const noexcept { return municipios_filtrados_; }
    std::size_t municipio_activo_index() const noexcept { return municipio_idx_; }

    void ciclar_pais(model::Obra& obra, codes::ConfiguracionVientoGlobal3d* cfg_viento_opt = nullptr);
    void seleccionar_municipio_index(
        std::size_t idx,
        model::Obra& obra,
        codes::ConfiguracionVientoGlobal3d* cfg_viento_opt = nullptr
    );
    bool seleccionar_municipio_por_nombre(
        std::string_view nombre,
        model::Obra& obra,
        codes::ConfiguracionVientoGlobal3d* cfg_viento_opt = nullptr
    );

    void ciclar_norma(const model::Obra& obra);
    void ciclar_zona_climatica(const model::Obra& obra);
    void ciclar_exposicion(const model::Obra& obra);
    void ciclar_condicion_termica(const model::Obra& obra);

    void actualizar_previsualizacion(const model::Obra& obra);
    bool apply_to_obra(model::Obra& obra);

    const codes::ResumenGeneracionNieveHielo3d& resumen_actual() const noexcept { return resumen_; }
    std::string generar_listado_justificativo(const model::Obra& obra) const;
    const std::string& ultimo_mensaje() const noexcept { return ultimo_mensaje_; }

private:
    void recargar_lista_municipios_pais();

    std::size_t active_tab_idx_{0};
    codes::ConfiguracionNieveHieloGlobal3d cfg_{};
    std::vector<codes::RegistroTerminoMunicipal> municipios_filtrados_;
    std::size_t municipio_idx_{0};
    codes::ResumenGeneracionNieveHielo3d resumen_{};
    std::string ultimo_mensaje_;
};

/**
 * @brief Fase 24 (A-067 / P-25.1 / T-052): Diálogo Modal Interactivo de Forjados de Chapa Colaborante (`forchapa.dll`),
 *        Forjados de Viguetas Metálicas / *Steel Joists* SJI (`viguejst.dll`) y Vigas Mixtas con Pernos Nelson (`vgmixta.dll`).
 */
class DialogoForjadosMixtosJoistsYVigasMixtas {
public:
    DialogoForjadosMixtosJoistsYVigasMixtas() = default;

    void load_from_obra(const model::Obra& obra, std::size_t initial_tab = 0);

    std::size_t active_tab_index() const noexcept { return active_tab_idx_; }
    void set_active_tab_index(std::size_t idx) noexcept { active_tab_idx_ = idx % 3; }

    codes::ConfiguracionForjadoChapaColaborante& cfg_chapa_mut() noexcept { return cfg_chapa_; }
    const codes::ConfiguracionForjadoChapaColaborante& cfg_chapa() const noexcept { return cfg_chapa_; }
    const codes::ResultadoForjadoChapaColaborante& res_chapa() const noexcept { return res_chapa_; }

    codes::ConfiguracionForjadoViguetasJoist& cfg_joist_mut() noexcept { return cfg_joist_; }
    const codes::ConfiguracionForjadoViguetasJoist& cfg_joist() const noexcept { return cfg_joist_; }
    const codes::ResultadoForjadoViguetasJoist& res_joist() const noexcept { return res_joist_; }

    codes::ConfiguracionVigaMixtaConectores& cfg_viga_mut() noexcept { return cfg_viga_; }
    const codes::ConfiguracionVigaMixtaConectores& cfg_viga() const noexcept { return cfg_viga_; }
    const codes::ResultadoVigaMixtaConectores& res_viga() const noexcept { return res_viga_; }

    void ciclar_norma();
    void ciclar_chapa_colaborante();
    void ciclar_vigueta_joist();
    void ciclar_perno_nelson();
    void ciclar_orientacion_chapa_viga();
    void dimensionar_conectores_optimos_viga();

    void recalcular_todo(const model::Obra& obra);
    bool apply_to_obra(model::Obra& obra);

    std::string generar_listado_justificativo() const;
    const std::string& ultimo_mensaje() const noexcept { return ultimo_mensaje_; }

private:
    std::size_t active_tab_idx_{0};
    codes::ConfiguracionForjadoChapaColaborante cfg_chapa_{};
    codes::ResultadoForjadoChapaColaborante res_chapa_{};
    codes::ConfiguracionForjadoViguetasJoist cfg_joist_{};
    codes::ResultadoForjadoViguetasJoist res_joist_{};
    codes::ConfiguracionVigaMixtaConectores cfg_viga_{};
    codes::ResultadoVigaMixtaConectores res_viga_{};
    std::string ultimo_mensaje_;
};

} // namespace cypeclon::gui



