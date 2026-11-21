#pragma once

#include "codes/normativa_engine.hpp"
#include "gui/docking_system.hpp"
#include "gui/theme_palette.hpp"
#include "model/obra.hpp"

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
    void set_modo_seleccionado(ModoCreacionNuevaObra modo) noexcept { modo_ = modo; }

    const std::string& ruta_fichero_importacion() const noexcept { return ruta_importacion_; }
    void set_ruta_fichero_importacion(std::string path) { ruta_importacion_ = std::move(path); }

    const std::string& proyecto_bimserver_id() const noexcept { return proyecto_bimserver_id_; }
    void set_proyecto_bimserver_id(std::string id) { proyecto_bimserver_id_ = std::move(id); }

    // Previsualización vectorial 3D en CypeAreaDibujo (629, 384, 672x320)
    const std::vector<WireframeSegment3d>& preview_wireframe_3d() const noexcept { return preview_segments_; }

    codes::ConfiguracionGeneradorPorticos& config_generador_porticos_mut() noexcept { return cfg_porticos_; }
    const codes::ConfiguracionGeneradorPorticos& config_generador_porticos() const noexcept { return cfg_porticos_; }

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
    std::string proyecto_bimserver_id_;
    codes::ConfiguracionGeneradorPorticos cfg_porticos_{};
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

} // namespace cypeclon::gui

