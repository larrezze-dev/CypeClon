#pragma once

#include "cad/cad_engine.hpp"
#include "cad/results_visualization_engine.hpp"
#include "codes/design_check_engine.hpp"
#include "connections/connections_engine.hpp"
#include "foundation/foundation_engine.hpp"
#include "gui/docking_system.hpp"
#include "gui/ribbon_catalog.hpp"
#include "gui/theme_palette.hpp"
#include "gui/welcome_and_dialogs.hpp"
#include "io/reports_drawings_bim_engine.hpp"
#include "model/obra.hpp"
#include "solver/solver_engine.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace cypeclon::gui {

struct RibbonTabSpec {
  std::string id;
  std::string title;
  std::vector<std::string> groups;
};

enum class ActiveModalDialog : std::uint8_t {
  None = 0,
  NuevaObraClave = 1,     ///< 02_dialog_nueva_obra.png (537x285)
  AsistenteNuevaObra = 2, ///< 03_dialog_wizard_nueva_obra.png (682x457)
  DatosGenerales =
      3, ///< 04_dialog_step4.png / 14_dialog_datos_generales.png (848x774)
  EstadosLimite = 4,     ///< 05_dialog_step5.png (358x438)
  CoordenadasExactas = 5,///< Fase 14 (A-035): Cuadro interactivo / modal de
                         ///< entrada exacta (X,Y,Z) / (dX,dY,dZ)
  NudoVinculacionExterior = 6, ///< Fase 14 (A-036): `Nudo_Describir_Vinc_Ext`
  NudoVinculacionInterior = 7, ///< Fase 14 (A-036): `Nudo_Describir_Vinc_Int`
  BarraDescribirPerfil = 8,    ///< Fase 14 (A-036): `Barra_Describir` / `Barra_DescribirMaterial`
  BarraDisposicion = 9,        ///< Fase 14 (A-036): `Barra_DescribirEnrase`
  BarraPandeo = 10,            ///< Fase 14 (A-036): `Barra_Pandeo`
  BarraPandeoLateral = 11,     ///< Fase 14 (A-036): `Barra_Pandeo_Lateral`
  BarraFlechaLimite = 12,      ///< Fase 14 (A-036): `Barra_Flecha_Limite`
  BarraEmpotramiento = 13,     ///< Fase 14 (A-036): `Barra_Articular` / `Barra_Empotramiento_Extremos_Pieza`
  CargaNudo = 14,              ///< Fase 14 (A-037): `Carga_nudo_nueva_carga` / `Carga_nudo_editar_carga` / `Carga_nudo_desp_y_giros_prescritos`
  CargaBarra = 15,             ///< Fase 14 (A-037): `Carga_barra_nueva_carga` / `Carga_barra_editar_carga` / `Editar_hipotesis_cargas_barras`
  CargaSuperficialPanyo = 16,  ///< Fase 14 (A-037): `nueva_superficie_carga` / `editar_superficie_carga` / `Editar_hipotesis_superficie_carga`
  CargaLamina = 17,            ///< Fase 14 (A-037): `nueva_carga_lamina` / `editar_carga_lamina` / `editar_hipotesis_cargas_laminas`
  GeneradorPorticos = 18,      ///< Fase 14 (A-038): `ed3genport` — Diálogo modal interactivo del Generador de Pórticos
  ImportacionDxfIfc = 19,      ///< Fase 14 (A-038): Asistente de importación DXF/TXT e IFC con selector de archivo
  ConsultaResultados3d = 20,   ///< Fase 14 (A-039): `Calculo_esfuerzos3D` — Consulta interactiva de resultados 3D
  EdicionElementoCimentacion = 21, ///< Fase 14 (A-039): `editar_zapata` / `editar_encepado` / `editar_viga_atado`
  EdicionPlacaAnclaje = 22,    ///< Fase 14 (A-039): `PlacasAnclaje_Editar` / `Placas_Anclaje_editar`
  ExportacionFichero = 23,     ///< Fase 14 (A-039): Exportar Listados, Planos y Modelos BIM a disco (`GetSaveFileNameW`)
  EditorPilarHormigon = 24,    ///< Fase 15 (A-040): `pilares_armaduras` — Editor Avanzado de Pilares H.A. (diagrama N-My-Mz / Bresler)
  EditorVigaPorticoHormigon = 25, ///< Fase 15 (A-040): `pv_ed_editar_todos_portico` — Editor Avanzado de Pórticos/Vigas H.A. (As,nec vs As,disp)
  EditorUnionMetalica = 26,    ///< Fase 15 (A-040): `ued_editar` — Editor de Uniones Soldadas y Atornilladas (curva M-phi y despiece 3D)
  GestionArchivosEd3 = 27,     ///< Fase 15 (A-041): `Archivo_GestionArchivos` — Gestión interactiva de proyectos `.ed3`
  RejillaTrabajo = 28,         ///< Fase 16 (A-043): `Planos_Rejilla` — Configuración interactiva de Rejilla 3D de trabajo
  PushoverCapacidad = 29,      ///< Fase 16 (A-044): `PO_curva_capacidad` — Curva de Capacidad Pushover N2, Espectro ADRS y Rótulas Plásticas
  ResistenciaFuego = 30,       ///< Fase 16 (A-044): `Resistencia_Fuego_Datos_Comprobacion` — Configuración de Protección al Fuego
  OpcionesCimentacion = 31,    ///< Fase 16 (A-045): `opciones_*` / `tablas_armado_*` — Opciones y Tablas de Armado de Cimentación
  PropiedadesLaminaMef = 32,   ///< Fase 17 (A-047): `lamef_desc_seccion` / `lamef_vinc_*` / `lamef_bandas_integracion` / `lamef_edfrig`
  BibliotecaPerfiles = 33,     ///< Fase 17 (A-047): `Gestion_biblioteca_perfiles` / `biblioteca_catalogos` — Series y Catálogos de Fabricante
  GestionCapasReferencias = 34,///< Fase 17 (A-048): `Planos_Referencias` / `Planos_MostrarOcultar` / `Obra_opcs_numeracion`
  NivelesPlantas = 35,         ///< Fase 18 (A-050): `Planos_Niveles` / `Obra_Plantas` / `Obra_niveles` — Gestión de Niveles Horizontales
  CuadrosTirantesRotulas = 36, ///< Fase 18 (A-050): `Barra_Tirantes` / `PO_rotulas` / `PO_asignar_rotulas` — Cruces de San Andrés y Rótulas FEMA 356
  CompositorPlanosObra = 37,   ///< Fase 18 (A-051): `Archivo_Planos` / `Obra_Mediciones` — Composición y Previsualización de Planos 2D/3D y Mediciones
  GestionVistasMdi = 38,       ///< Fase 19 (A-052): `Ventana_AbrirNueva` / `Ventana_2D` / `Ventana_3D` / `Ventana_Seleccionar` (`dispoMDI.dll`)
  PiezasAgrupacionesFlecha = 39, ///< Fase 19 (A-053): `Barra_CrearPieza` / `Barra_Agrupar` / `Barra_Desagrupar` / `Barra_Crear_grupo_flecha` (`compflecha.dll`)
  ConfiguradorListadosObra = 40, ///< Fase 19 (A-054): `Archivo_Listados` / `Ayuda_MemoriaCalculo` (`listados.dll`, `plalist.dll`)
  DiafragmasYLigaduras = 41,   ///< Fase 20 (A-055): `opc_diafragmas` / `mod_ed_diafragma_nudo` / `gen_diafrags` / `Nudo_Ligaduras` (`calcesf.dll`)
  ComprobacionBarraDetallada = 42, ///< Fase 20 (A-056): `Calculo_comprueba_elementos` / `Calculo_comprobaciones_ELU` (`compsec.dll`, `gestcomp.dll`, `perfil2.dll`)
  BimServerCenter = 43,        ///< Fase 20 (A-057): `vincular_bim` / `desvincular_BIM` / `actualizar_bim` / `exportar_bim` (`bimcenter.dll`, `bimifc.dll`)
  HipotesisYCombinaciones = 44,///< Fase 21 (A-058): `ghipocal.dll`, `sestlim.dll`, `combs.dll`, `Carga_hipotesis_vista`
  PlantillasDxfYEscalasCargas = 45, ///< Fase 21 (A-059): `Planos_PlantillasDXF`, `dxflib.dll`, `cyplanobj.dll`, `Carga_escalas`, `Carga_visible`
  AnalisisModalYPandeoGlobal = 46,  ///< Fase 21 (A-060): `Calculo_CalcModal`, `Calculo_CalcPan`, `Calculo_sismo_dinamico`, `sismocal.dll`, `cyopensees.dll`
  AnalisisNoLinealYPandeoBarras = 47, ///< Fase 22 (A-061): `Calculo_CombsANL`, `Calculo_GruAnPan`, `Calculo_CombsPanL`, `Calculo_AsignaCoefsPan` (`combsanl.dll`, `elements.dll`)
  VisorIncidenciasYEmpresillado = 48, ///< Fase 22 (A-062): `Calculo_mostrar_errores`, `Calculo_MostrarErrores`, `uaut_consultar_incidencias`, `Calculo_Empresillado` (`gestcomp.dll`, `piezamet.dll`)
  OpcionesUnionesYEncepadosPilotes = 49, ///< Fase 22 (A-063): `uaut_opcs_calculo`, `ued_agrupar`, `ued_Buscar`, `opciones_encepados` (`uniones.dll`, `compencep.dll`, `encepado.dll`, `pilotes.dll`, `micropilotes.dll`, `vigacim.dll`)
  GeneradorViento3dYOrografia = 50,      ///< Fase 23 (A-065): `Carga_viento_global_3d` (`veviento.dll`, `compviento.dll`, `vientoorog.dll`, `ec1.dll`, `frnv.dll`, `asce.dll`)
  GeneradorNieveHieloMunicipio3d = 51,   ///< Fase 23 (A-066): `Carga_nieve_global_3d` (`ec1.dll`, `ctesebas.dll`, `asce.dll`, `pobesp.dll`, `bpzonmap.dll`)
  ForjadosMixtosJoistsYVigasMixtas = 52  ///< Fase 24 (A-067): `Panyo_ForjadoColaborante`, `Barra_VigaMixta` (`forchapa.dll`, `viguejst.dll`, `vgmixta.dll`)
};

/**
 * @brief Estado del rectángulo de selección por Ventana / Captura en el lienzo 3D (`CadPicker::select_box` — Fase 17 / A-046).
 */
struct SelectionBoxState {
  bool dragging{false};
  int start_x{0};
  int start_y{0};
  int current_x{0};
  int current_y{0};

  cad::SelectionBoxMode effective_mode() const noexcept {
    return (current_x >= start_x) ? cad::SelectionBoxMode::WindowInside
                                  : cad::SelectionBoxMode::CrossingCapture;
  }
};

/**
 * @brief Estado del reproductor de Animación Armónica en Tiempo Real de Deformada 3D,
 * Modos de Vibración Sísmicos y Modos de Pandeo (`ve3animdef_*` + `WM_TIMER` — Fase 17 / A-048).
 */
struct AnimationPlayerState {
  bool playing{false};
  double phase_rad{1.5707963267948966}; ///< pi/2 = deformación máxima (+1.0)
  double angular_speed_rad_s{3.14159265358979323846}; ///< 0.5 Hz por defecto (pi rad/s)
  double speed_multiplier{1.0}; ///< Multiplicador de velocidad (0.25x .. 4.0x)
  std::uint32_t frame_counter{0};
};

/**
 * @brief Estado del submenú desplegable activo del Ribbon (`SubmenuDesplegable` / `SubmenuModeless` — Fase 16 / A-042).
 */
struct OpenRibbonSubmenuState {
  bool visible{false};
  std::string parent_command_id;
  std::string parent_title;
  int anchor_x{0};
  int anchor_y{0};
  std::vector<RibbonCommandItem> items;
};

/**
 * @brief Opción individual en el menú contextual emergente del lienzo 3D (`CypeAreaDibujo` — Fase 15 / A-041).
 */
struct ContextMenu3dItem {
  std::string command_id;
  std::string label;
  bool enabled{true};
};

/**
 * @brief Estado del menú contextual del lienzo 3D OpenGL (`CypeAreaDibujo` — Fase 15 / A-041).
 */
struct ContextMenu3dState {
  bool visible{false};
  int screen_x{0};
  int screen_y{0};
  std::optional<cad::PickHit> target_entity{};
  std::vector<ContextMenu3dItem> items;
};

/**
 * @brief Estado de dibujo y edición interactiva en el lienzo 3D OpenGL
 * (`CypeAreaDibujo` — Fase 14 / A-035).
 */
struct InteractiveDrawingState {
  double cota_trabajo_actual_m{
      0.0}; ///< Plano horizontal de trabajo Z = cota_trabajo_actual_m (por
            ///< defecto Z = 0.0 m)
  std::string active_bar_profile{
      "IPE 200"}; ///< Perfil activo al introducir barras (`Barra_Nueva`)
  std::string active_bar_material{
      "S275"}; ///< Material activo al introducir barras (`Barra_Nueva`)
  double active_shell_thickness_m{
      0.20}; ///< Espesor activo al introducir láminas (`Lamina_Nueva` /
             ///< `lamef_nueva_lamina`)
  std::string active_shell_material{
      "C25/30"}; ///< Material activo al introducir láminas
  core::Vec3d active_panyo_dir_reparto{
      1.0, 0.0, 0.0}; ///< Dirección de reparto por defecto en `Panyo_Nuevo` /
                      ///< `nuevo_panyo`

  // Estado de captura (Snap) y coordenadas del cursor en vivo
  cad::SnapResult current_snap{};
  core::Vec3d current_cursor_world{0.0, 0.0, 0.0};

  // Estado de 2 pasos para `Barra_Nueva` y `Nudo_Mover` y `nueva_viga_atado` /
  // `nueva_viga_centradora`
  bool has_step1_point{false};
  std::uint32_t step1_nudo_id{0};
  core::Vec3d step1_world_pos{0.0, 0.0, 0.0};
  double rubber_band_length_m{0.0};

  // Estado poligonal multiclic para `Lamina_Nueva` (`lamef_nueva_lamina`) y
  // `Panyo_Nuevo` (`nuevo_panyo`)
  std::vector<core::Vec3d> polygon_vertices;
  bool snapped_to_first_polygon_vertex{false};

  // Fase 23 (A-064): Paso interactivo de dirección de reparto y operaciones de 2 pasos sobre Paños y Cargas Superficiales
  bool awaiting_panyo_dir_reparto{false};
  std::uint32_t pending_panyo_id{0};
  std::size_t pending_panyo_vertex_idx{0};

  // Estado del cuadro interactivo / modal de entrada exacta de coordenadas
  // (X,Y,Z) o incrementos (dX,dY,dZ)
  bool coord_input_relative{false};
  double coord_input_x_m{0.0};
  double coord_input_y_m{0.0};
  double coord_input_z_m{0.0};
  std::string coord_quick_expression{"0.0, 0.0, 0.0"};
};

/**
 * @brief Marco de ventana principal de CypeClon equivalente a `CypeAplicacion`
 * / `CypeMiniSolapas` documentado en `rea_evidence/ui_menus_and_tabs_spec.md`.
 */
class AppWindow {
public:
  AppWindow();

  // Acceso al modelo de obra (ed3datos_t + plcdatos_t)
  const model::Obra &obra() const noexcept { return obra_; }
  model::Obra &obra_mut() noexcept { return obra_; }

  // Submódulos de Fase 2 (P-03.1, P-03.2, P-03.3)
  ThemePalette &palette() noexcept { return palette_; }
  const ThemePalette &palette() const noexcept { return palette_; }

  DockingSystem &docking() noexcept { return docking_; }
  const DockingSystem &docking() const noexcept { return docking_; }

  RibbonCatalog &ribbon() noexcept { return ribbon_; }
  const RibbonCatalog &ribbon() const noexcept { return ribbon_; }

  WelcomeScreenModel &welcome_screen() noexcept { return welcome_; }
  const WelcomeScreenModel &welcome_screen() const noexcept { return welcome_; }

  DialogoNuevaObra &dlg_nueva_obra() noexcept { return dlg_nueva_obra_; }
  const DialogoNuevaObra &dlg_nueva_obra() const noexcept {
    return dlg_nueva_obra_;
  }

  AsistenteNuevaObra &wizard_nueva_obra() noexcept {
    return wizard_nueva_obra_;
  }
  const AsistenteNuevaObra &wizard_nueva_obra() const noexcept {
    return wizard_nueva_obra_;
  }

  DialogoDatosGenerales &dlg_datos_generales() noexcept {
    return dlg_datos_generales_;
  }
  const DialogoDatosGenerales &dlg_datos_generales() const noexcept {
    return dlg_datos_generales_;
  }

  // Fase 14 (A-036 / P-15.2 / T-021): Diálogos modales interactivos de Nudos y Propiedades de Barras
  DialogoVinculacionExteriorNudo &dlg_vinc_ext_nudo() noexcept {
    return dlg_vinc_ext_nudo_;
  }
  const DialogoVinculacionExteriorNudo &dlg_vinc_ext_nudo() const noexcept {
    return dlg_vinc_ext_nudo_;
  }

  DialogoVinculacionInteriorNudo &dlg_vinc_int_nudo() noexcept {
    return dlg_vinc_int_nudo_;
  }
  const DialogoVinculacionInteriorNudo &dlg_vinc_int_nudo() const noexcept {
    return dlg_vinc_int_nudo_;
  }

  DialogoDescribirPerfilBarra &dlg_describir_barra() noexcept {
    return dlg_describir_barra_;
  }
  const DialogoDescribirPerfilBarra &dlg_describir_barra() const noexcept {
    return dlg_describir_barra_;
  }

  DialogoDisposicionBarra &dlg_disposicion_barra() noexcept {
    return dlg_disposicion_barra_;
  }
  const DialogoDisposicionBarra &dlg_disposicion_barra() const noexcept {
    return dlg_disposicion_barra_;
  }

  DialogoPandeoBarra &dlg_pandeo_barra() noexcept { return dlg_pandeo_barra_; }
  const DialogoPandeoBarra &dlg_pandeo_barra() const noexcept {
    return dlg_pandeo_barra_;
  }

  DialogoPandeoLateralBarra &dlg_pandeo_lateral_barra() noexcept {
    return dlg_pandeo_lateral_barra_;
  }
  const DialogoPandeoLateralBarra &dlg_pandeo_lateral_barra() const noexcept {
    return dlg_pandeo_lateral_barra_;
  }

  DialogoFlechaLimiteBarra &dlg_flecha_barra() noexcept {
    return dlg_flecha_barra_;
  }
  const DialogoFlechaLimiteBarra &dlg_flecha_barra() const noexcept {
    return dlg_flecha_barra_;
  }

  DialogoEmpotramientoBarra &dlg_empotramiento_barra() noexcept {
    return dlg_empotramiento_barra_;
  }
  const DialogoEmpotramientoBarra &dlg_empotramiento_barra() const noexcept {
    return dlg_empotramiento_barra_;
  }

  // Fase 14 (A-037 / P-15.3 / T-022): Diálogos modales interactivos de Cargas
  DialogoCargaNudo &dlg_carga_nudo() noexcept { return dlg_carga_nudo_; }
  const DialogoCargaNudo &dlg_carga_nudo() const noexcept {
    return dlg_carga_nudo_;
  }

  DialogoCargaBarra &dlg_carga_barra() noexcept { return dlg_carga_barra_; }
  const DialogoCargaBarra &dlg_carga_barra() const noexcept {
    return dlg_carga_barra_;
  }

  DialogoCargaSuperficialPanyo &dlg_carga_superficial_panyo() noexcept {
    return dlg_carga_panyo_;
  }
  const DialogoCargaSuperficialPanyo &
  dlg_carga_superficial_panyo() const noexcept {
    return dlg_carga_panyo_;
  }
  DialogoCargaSuperficialPanyo &dlg_carga_panyo() noexcept {
    return dlg_carga_panyo_;
  }
  const DialogoCargaSuperficialPanyo &dlg_carga_panyo() const noexcept {
    return dlg_carga_panyo_;
  }

  DialogoCargaLamina &dlg_carga_lamina() noexcept { return dlg_carga_lamina_; }
  const DialogoCargaLamina &dlg_carga_lamina() const noexcept {
    return dlg_carga_lamina_;
  }

  // Fase 14 (A-038 / P-15.4 / T-023): Diálogo modal interactivo del Generador de Pórticos (`ed3genport`)
  DialogoGeneradorPorticos &dlg_generador_porticos() noexcept {
    return dlg_generador_porticos_;
  }
  const DialogoGeneradorPorticos &dlg_generador_porticos() const noexcept {
    return dlg_generador_porticos_;
  }

  // Fase 14 (A-039 / P-15.5 / T-024): Diálogos modales de Consulta de Resultados 3D, Cimentación, Placas de Anclaje y Exportación a Disco
  DialogoConsultaResultados3d &dlg_consulta_resultados_3d() noexcept {
    return dlg_consulta_resultados_3d_;
  }
  const DialogoConsultaResultados3d &dlg_consulta_resultados_3d() const noexcept {
    return dlg_consulta_resultados_3d_;
  }

  DialogoEdicionElementoCimentacion &dlg_edicion_cimentacion() noexcept {
    return dlg_edicion_cimentacion_;
  }
  const DialogoEdicionElementoCimentacion &dlg_edicion_cimentacion() const noexcept {
    return dlg_edicion_cimentacion_;
  }

  DialogoEdicionPlacaAnclaje &dlg_edicion_placa_anclaje() noexcept {
    return dlg_edicion_placa_anclaje_;
  }
  const DialogoEdicionPlacaAnclaje &dlg_edicion_placa_anclaje() const noexcept {
    return dlg_edicion_placa_anclaje_;
  }

  DialogoExportacionFichero &dlg_exportacion_fichero() noexcept {
    return dlg_exportacion_fichero_;
  }
  const DialogoExportacionFichero &dlg_exportacion_fichero() const noexcept {
    return dlg_exportacion_fichero_;
  }

  // Fase 15 (A-040 / P-16.1 / T-025): Diálogos modales de Editores Avanzados de Pilares H.A., Vigas/Pórticos H.A. y Uniones Metálicas
  DialogoEditorPilarHormigon &dlg_editor_pilar_hormigon() noexcept {
    return dlg_editor_pilar_hormigon_;
  }
  const DialogoEditorPilarHormigon &dlg_editor_pilar_hormigon() const noexcept {
    return dlg_editor_pilar_hormigon_;
  }

  DialogoEditorVigaPorticoHormigon &dlg_editor_viga_hormigon() noexcept {
    return dlg_editor_viga_hormigon_;
  }
  const DialogoEditorVigaPorticoHormigon &dlg_editor_viga_hormigon() const noexcept {
    return dlg_editor_viga_hormigon_;
  }

  DialogoEditorUnionMetalica &dlg_editor_union_metalica() noexcept {
    return dlg_editor_union_metalica_;
  }
  const DialogoEditorUnionMetalica &dlg_editor_union_metalica() const noexcept {
    return dlg_editor_union_metalica_;
  }

  // Fase 15 (A-041 / P-16.2 / T-026): Diálogo modal de Gestión de Archivos `.ed3`
  DialogoGestionArchivosEd3 &dlg_gestion_archivos_ed3() noexcept {
    return dlg_gestion_archivos_ed3_;
  }
  const DialogoGestionArchivosEd3 &dlg_gestion_archivos_ed3() const noexcept {
    return dlg_gestion_archivos_ed3_;
  }

  // Fase 16 (A-043, A-044, A-045): Diálogos modales de Rejilla 3D, Pushover N2, Resistencia al Fuego y Opciones/Tablas de Cimentación
  DialogoRejillaTrabajo &dlg_rejilla_trabajo() noexcept { return dlg_rejilla_trabajo_; }
  const DialogoRejillaTrabajo &dlg_rejilla_trabajo() const noexcept { return dlg_rejilla_trabajo_; }

  DialogoPushoverCapacidad &dlg_pushover_capacidad() noexcept { return dlg_pushover_capacidad_; }
  const DialogoPushoverCapacidad &dlg_pushover_capacidad() const noexcept { return dlg_pushover_capacidad_; }

  DialogoResistenciaFuego &dlg_resistencia_fuego() noexcept { return dlg_resistencia_fuego_; }
  const DialogoResistenciaFuego &dlg_resistencia_fuego() const noexcept { return dlg_resistencia_fuego_; }

  DialogoOpcionesCimentacion &dlg_opciones_cimentacion() noexcept { return dlg_opciones_cimentacion_; }
  const DialogoOpcionesCimentacion &dlg_opciones_cimentacion() const noexcept { return dlg_opciones_cimentacion_; }

  // Fase 17 (A-047 y A-048): Diálogos modales de Láminas MEF, Biblioteca de Perfiles/Catálogos y Gestión de Capas/Referencias
  DialogoPropiedadesLaminaMef &dlg_propiedades_lamina_mef() noexcept { return dlg_propiedades_lamina_mef_; }
  const DialogoPropiedadesLaminaMef &dlg_propiedades_lamina_mef() const noexcept { return dlg_propiedades_lamina_mef_; }

  DialogoBibliotecaPerfiles &dlg_biblioteca_perfiles() noexcept { return dlg_biblioteca_perfiles_; }
  const DialogoBibliotecaPerfiles &dlg_biblioteca_perfiles() const noexcept { return dlg_biblioteca_perfiles_; }

  DialogoGestionCapasReferencias &dlg_gestion_capas_referencias() noexcept { return dlg_gestion_capas_referencias_; }
  const DialogoGestionCapasReferencias &dlg_gestion_capas_referencias() const noexcept { return dlg_gestion_capas_referencias_; }

  const ConfiguracionReferenciasLienzo3d &referencias_lienzo_3d() const noexcept { return referencias_lienzo_3d_; }
  ConfiguracionReferenciasLienzo3d &referencias_lienzo_3d_mut() noexcept { return referencias_lienzo_3d_; }

  // Fase 18 (A-049, A-050, A-051): Proyección 2D/3D de Etiquetas en Lienzo OpenGL, Niveles/Plantas, Tirantes/Rótulas y Compositor de Planos
  DialogoNivelesPlantas &dlg_niveles_plantas() noexcept { return dlg_niveles_plantas_; }
  const DialogoNivelesPlantas &dlg_niveles_plantas() const noexcept { return dlg_niveles_plantas_; }

  DialogoCuadrosTirantesRotulas &dlg_cuadros_tirantes_rotulas() noexcept { return dlg_cuadros_tirantes_rotulas_; }
  const DialogoCuadrosTirantesRotulas &dlg_cuadros_tirantes_rotulas() const noexcept { return dlg_cuadros_tirantes_rotulas_; }

  DialogoCompositorPlanosObra &dlg_compositor_planos_obra() noexcept { return dlg_compositor_planos_obra_; }
  const DialogoCompositorPlanosObra &dlg_compositor_planos_obra() const noexcept { return dlg_compositor_planos_obra_; }

  std::vector<ProjectedViewportLabel2d> build_projected_viewport_labels(int viewport_w, int viewport_h) const;
  const std::vector<ProjectedViewportLabel2d> &last_projected_viewport_labels() const noexcept {
    return last_projected_viewport_labels_;
  }
  bool representar_usando_colores_capas() const noexcept {
    return docking_.panel_capas().representar_usando_colores_capas;
  }
  void set_representar_usando_colores_capas(bool enabled) noexcept;

  bool open_niveles_plantas_dialog();
  bool confirm_niveles_plantas_dialog();
  bool open_cuadros_tirantes_rotulas_dialog(std::size_t initial_tab = 0);
  bool confirm_cuadros_tirantes_rotulas_dialog();
  bool open_compositor_planos_obra_dialog();
  bool confirm_compositor_planos_obra_dialog(std::string_view format_ext = "DXF");

  // Fase 19 (A-052, A-053, A-054): Diálogos Modales de Ventanas 2D/3D MDI, Piezas/Agrupaciones/Flecha y Configurador de Listados por Capítulos
  DialogoGestionVistasMdi &dlg_gestion_vistas_mdi() noexcept { return dlg_gestion_vistas_mdi_; }
  const DialogoGestionVistasMdi &dlg_gestion_vistas_mdi() const noexcept { return dlg_gestion_vistas_mdi_; }

  DialogoPiezasAgrupacionesFlecha &dlg_piezas_agrupaciones_flecha() noexcept { return dlg_piezas_agrupaciones_flecha_; }
  const DialogoPiezasAgrupacionesFlecha &dlg_piezas_agrupaciones_flecha() const noexcept { return dlg_piezas_agrupaciones_flecha_; }

  DialogoConfiguradorListadosObra &dlg_configurador_listados_obra() noexcept { return dlg_configurador_listados_obra_; }
  const DialogoConfiguradorListadosObra &dlg_configurador_listados_obra() const noexcept { return dlg_configurador_listados_obra_; }

  bool open_gestion_vistas_mdi_dialog(ModoCreacionVistaMdi initial_mode = ModoCreacionVistaMdi::Vista3dGeneral);
  bool confirm_gestion_vistas_mdi_dialog();
  bool open_piezas_agrupaciones_flecha_dialog(std::size_t initial_tab = 0);
  bool confirm_piezas_agrupaciones_flecha_dialog();
  bool open_configurador_listados_obra_dialog();
  bool confirm_configurador_listados_obra_dialog(
      io::FormatoExportacionListado formato = io::FormatoExportacionListado::HTML);

  // Fase 20 (A-055, A-056, A-057): Diálogos Modales de Diafragmas Rígidos y Ligaduras de Nudos, Comprobación por Barra y BIMserver.center
  DialogoDiafragmasYLigaduras &dlg_diafragmas_y_ligaduras() noexcept { return dlg_diafragmas_y_ligaduras_; }
  const DialogoDiafragmasYLigaduras &dlg_diafragmas_y_ligaduras() const noexcept { return dlg_diafragmas_y_ligaduras_; }

  DialogoComprobacionBarraDetallada &dlg_comprobacion_barra_detallada() noexcept { return dlg_comprobacion_barra_detallada_; }
  const DialogoComprobacionBarraDetallada &dlg_comprobacion_barra_detallada() const noexcept { return dlg_comprobacion_barra_detallada_; }

  DialogoBimServerCenter &dlg_bim_server_center() noexcept { return dlg_bim_server_center_; }
  const DialogoBimServerCenter &dlg_bim_server_center() const noexcept { return dlg_bim_server_center_; }

  bool open_diafragmas_y_ligaduras_dialog(std::size_t initial_tab = 0);
  bool confirm_diafragmas_y_ligaduras_dialog();
  bool open_comprobacion_barra_detallada_dialog(std::uint32_t barra_id = 0);
  bool confirm_comprobacion_barra_detallada_dialog();
  bool open_bim_server_center_dialog(std::string_view comando_inicial = "exportar_bim");
  bool confirm_bim_server_center_dialog(bool escribir_en_disco = true);

  // Fase 21 (A-058, A-059, A-060): Diálogos Modales de Hipótesis Adicionales y Combinaciones, Plantillas DXF/DWG y Escalas de Cargas, y Análisis Modal/Pandeo Global
  DialogoHipotesisYCombinaciones &dlg_hipotesis_y_combinaciones() noexcept { return dlg_hipotesis_y_combinaciones_; }
  const DialogoHipotesisYCombinaciones &dlg_hipotesis_y_combinaciones() const noexcept { return dlg_hipotesis_y_combinaciones_; }

  DialogoPlantillasDxfYEscalasCargas &dlg_plantillas_dxf_y_escalas_cargas() noexcept { return dlg_plantillas_dxf_y_escalas_cargas_; }
  const DialogoPlantillasDxfYEscalasCargas &dlg_plantillas_dxf_y_escalas_cargas() const noexcept { return dlg_plantillas_dxf_y_escalas_cargas_; }

  DialogoAnalisisModalYPandeoGlobal &dlg_analisis_modal_y_pandeo_global() noexcept { return dlg_analisis_modal_y_pandeo_global_; }
  const DialogoAnalisisModalYPandeoGlobal &dlg_analisis_modal_y_pandeo_global() const noexcept { return dlg_analisis_modal_y_pandeo_global_; }

  bool open_hipotesis_y_combinaciones_dialog(std::size_t initial_tab = 0);
  bool confirm_hipotesis_y_combinaciones_dialog();
  bool open_plantillas_dxf_y_escalas_cargas_dialog(std::size_t initial_tab = 0);
  bool confirm_plantillas_dxf_y_escalas_cargas_dialog();
  bool open_analisis_modal_y_pandeo_global_dialog(std::size_t initial_tab = 0);
  bool confirm_analisis_modal_y_pandeo_global_dialog();

  // Fase 22 (A-061, A-062, A-063): Diálogos Modales de Análisis No Lineal/Pandeo por Barras, Visor Global de Incidencias/Empresillado y Opciones de Uniones + Encepados/Pilotes/Micropilotes
  DialogoAnalisisNoLinealYPandeoBarras &dlg_analisis_no_lineal_y_pandeo_barras() noexcept { return dlg_analisis_no_lineal_y_pandeo_barras_; }
  const DialogoAnalisisNoLinealYPandeoBarras &dlg_analisis_no_lineal_y_pandeo_barras() const noexcept { return dlg_analisis_no_lineal_y_pandeo_barras_; }

  DialogoVisorIncidenciasYEmpresillado &dlg_visor_incidencias_y_empresillado() noexcept { return dlg_visor_incidencias_y_empresillado_; }
  const DialogoVisorIncidenciasYEmpresillado &dlg_visor_incidencias_y_empresillado() const noexcept { return dlg_visor_incidencias_y_empresillado_; }

  DialogoOpcionesUnionesYEncepadosPilotes &dlg_opciones_uniones_y_encepados_pilotes() noexcept { return dlg_opciones_uniones_y_encepados_pilotes_; }
  const DialogoOpcionesUnionesYEncepadosPilotes &dlg_opciones_uniones_y_encepados_pilotes() const noexcept { return dlg_opciones_uniones_y_encepados_pilotes_; }

  bool open_analisis_no_lineal_y_pandeo_barras_dialog(std::size_t initial_tab = 0);
  bool confirm_analisis_no_lineal_y_pandeo_barras_dialog();

  bool open_visor_incidencias_y_empresillado_dialog(
      std::size_t initial_tab = 0,
      SubsistemaIncidenciaCalculo initial_filter = SubsistemaIncidenciaCalculo::Todos,
      std::uint32_t barra_id = 0);
  bool confirm_visor_incidencias_y_empresillado_dialog();
  bool focus_selected_incident_in_3d();
  bool jump_to_selected_incident_check_dialog();
  std::size_t redimensionar_incidencias_con_fallo();

  bool open_opciones_uniones_y_encepados_pilotes_dialog(
      std::size_t initial_tab = 0,
      std::uint32_t target_encepado_id = 0);
  bool confirm_opciones_uniones_y_encepados_pilotes_dialog();

  // Fase 23 (A-065 / P-24.2 / T-050): Diálogo Modal Interactivo de Viento 3D Global y Efectos Orográficos Direccionales
  DialogoGeneradorViento3dYOrografia &dlg_generador_viento_3d() noexcept { return dlg_generador_viento_3d_; }
  const DialogoGeneradorViento3dYOrografia &dlg_generador_viento_3d() const noexcept { return dlg_generador_viento_3d_; }
  bool open_generador_viento_3d_y_orografia_dialog(std::size_t initial_tab = 0);
  bool confirm_generador_viento_3d_y_orografia_dialog();

  // Fase 23 (A-066 / P-24.3 / T-051): Diálogo Modal Interactivo de Nieve 3D, Ventisqueros, Hielo, Lluvia y Base Municipal
  DialogoGeneradorNieveHieloMunicipio3d &dlg_generador_nieve_hielo_municipio_3d() noexcept { return dlg_generador_nieve_hielo_municipio_3d_; }
  const DialogoGeneradorNieveHieloMunicipio3d &dlg_generador_nieve_hielo_municipio_3d() const noexcept { return dlg_generador_nieve_hielo_municipio_3d_; }
  bool open_generador_nieve_hielo_municipio_3d_dialog(std::size_t initial_tab = 0);
  bool confirm_generador_nieve_hielo_municipio_3d_dialog();

  // Fase 24 (A-067 / P-25.1 / T-052): Diálogo Modal Interactivo de Forjados Colaborantes, Steel Joists y Vigas Mixtas
  DialogoForjadosMixtosJoistsYVigasMixtas &dlg_forjados_mixtos_y_vigas() noexcept { return dlg_forjados_mixtos_y_vigas_; }
  const DialogoForjadosMixtosJoistsYVigasMixtas &dlg_forjados_mixtos_y_vigas() const noexcept { return dlg_forjados_mixtos_y_vigas_; }
  bool open_forjados_mixtos_joists_y_vigas_mixtas_dialog(std::size_t initial_tab = 0);
  bool confirm_forjados_mixtos_joists_y_vigas_mixtas_dialog();

  // Submódulos de Fase 3: Motor CAD 2D/3D y Gestión de Vistas MDI (P-04.1,
  // P-04.2, P-04.3)
  cad::MdiViewManager &mdi_manager() noexcept { return mdi_manager_; }
  const cad::MdiViewManager &mdi_manager() const noexcept {
    return mdi_manager_;
  }

  cad::CadPicker &picker() noexcept { return picker_; }
  const cad::CadPicker &picker() const noexcept { return picker_; }

  cad::SnapEngine &snap_engine() noexcept { return snap_engine_; }
  const cad::SnapEngine &snap_engine() const noexcept { return snap_engine_; }

  cad::DimensionSystem &dimensions() noexcept { return dimensions_; }
  const cad::DimensionSystem &dimensions() const noexcept {
    return dimensions_;
  }

  cad::DxfTemplate &dxf_template() noexcept { return dxf_template_; }
  const cad::DxfTemplate &dxf_template() const noexcept {
    return dxf_template_;
  }

  cad::SceneTessellator &scene_tessellator() noexcept {
    return scene_tessellator_;
  }
  const cad::SceneTessellator &scene_tessellator() const noexcept {
    return scene_tessellator_;
  }

  cad::CadCategoryFilter build_category_filter() const noexcept;
  void sync_cad_configs_from_docking() noexcept;

  // Compatibilidad e inspección rápida de especificaciones de Ribbon
  const std::vector<RibbonTabSpec> &estructura_ribbon_tabs() const noexcept {
    return estructura_tabs_;
  }
  const std::vector<std::string> &cimentacion_ribbon_groups() const noexcept {
    return cimentacion_groups_;
  }

  // Conmutación de solapas inferiores ("METAL3D_ESTRUCTURA" <->
  // "ID_CIMENTACION")
  void switch_solapa(model::SolapaActiva nueva_solapa) noexcept;
  model::SolapaActiva active_solapa() const noexcept {
    return obra_.solapa_activa();
  }
  std::string_view active_solapa_internal_id() const noexcept;

  // Gestión de tema Claro / Oscuro (pnpaleta_set_dark_mode) y estilo Ribbon
  void set_dark_mode(bool dark) noexcept;
  bool is_dark_mode() const noexcept {
    return palette_.pnpaleta_get_dark_mode();
  }

  // Secuencia de diálogos modales y bienvenida
  ActiveModalDialog active_modal_dialog() const noexcept {
    return active_modal_;
  }
  void set_active_modal_dialog(ActiveModalDialog modal) noexcept {
    active_modal_ = modal;
  }
  void close_active_obra() noexcept;
  void clear_calculated_results() noexcept;
  void begin_nueva_obra_flow() noexcept;
  bool confirm_dialogo_nueva_obra();
  bool confirm_asistente_nueva_obra();
  bool confirm_dialogo_datos_generales();
  void step_back_modal_dialog() noexcept;
  void cancel_modal_dialog() noexcept;

  // Despachador de comandos de Ribbon y menús (entomenu.dll)
  bool execute_command(std::string_view command_id);
  const std::string &active_receptor_id() const noexcept {
    return active_receptor_id_;
  }
  const std::string &status_bar_text() const noexcept {
    return status_bar_text_;
  }

  // Fase 14 (A-035 / P-15.1 / T-020): Dibujo y edición interactiva en el lienzo
  // 3D OpenGL (`CypeAreaDibujo`)
  InteractiveDrawingState &drawing_state() noexcept { return drawing_state_; }
  const InteractiveDrawingState &drawing_state() const noexcept {
    return drawing_state_;
  }
  double cota_trabajo_actual_m() const noexcept {
    return drawing_state_.cota_trabajo_actual_m;
  }
  void set_cota_trabajo_actual_m(double z_m) noexcept;

  void cancel_interactive_tool_step() noexcept;
  cad::SnapResult update_viewport_cursor(int screen_x, int screen_y,
                                         int viewport_w, int viewport_h);
  bool handle_viewport_left_click(int screen_x, int screen_y, int viewport_w,
                                  int viewport_h);
  bool handle_viewport_double_click(int screen_x = 0, int screen_y = 0,
                                    int viewport_w = 0, int viewport_h = 0);
  bool handle_viewport_right_click();
  bool handle_global_enter_key();
  bool create_panyo_from_closed_bar_contour(const core::Vec3d &interior_pt);
  cad::LoadVisualScene3d build_active_loads_3d_scene() const;
  bool apply_exact_coordinate_input(const core::Vec3d &coords_or_delta,
                                    bool is_relative = false);
  bool apply_exact_coordinate_expression(std::string_view expr);
  bool confirm_exact_coordinates_dialog();

  // Fase 14 (A-036 / P-15.2 / T-021): Apertura y confirmación de diálogos modales de Nudos y Barras
  bool open_nudo_dialog_for_active_receptor(std::uint32_t nudo_id);
  bool open_barra_dialog_for_active_receptor(std::uint32_t barra_id);
  bool confirm_nudo_vinc_ext_dialog();
  bool confirm_nudo_vinc_int_dialog();
  bool confirm_barra_describir_dialog();
  bool confirm_barra_disposicion_dialog();
  bool confirm_barra_pandeo_dialog();
  bool confirm_barra_pandeo_lateral_dialog();
  bool confirm_barra_flecha_dialog();
  bool confirm_barra_empotramiento_dialog();
  bool confirm_active_node_or_bar_modal_dialog();

  // Fase 14 (A-037 / P-15.3 / T-022): Apertura y confirmación de diálogos modales de Cargas
  bool open_panyo_dialog_for_active_receptor(std::uint32_t panyo_id);
  bool open_lamina_dialog_for_active_receptor(std::uint32_t lamina_id);
  bool confirm_carga_nudo_dialog();
  bool confirm_carga_barra_dialog();
  bool confirm_carga_superficial_panyo_dialog();
  bool confirm_carga_panyo_dialog() { return confirm_carga_superficial_panyo_dialog(); }
  bool confirm_carga_lamina_dialog();
  bool confirm_active_load_modal_dialog();

  // Fase 14 (A-038 / P-15.4 / T-023): Apertura y confirmación del Generador de Pórticos e Importación DXF/TXT/IFC
  bool open_generador_porticos_dialog();
  bool confirm_generador_porticos_dialog();
  bool open_importacion_dxf_ifc_dialog(ModoCreacionNuevaObra modo);
  bool confirm_importacion_dxf_ifc_dialog();

  // Fase 14 (A-039 / P-15.5 / T-024): Apertura y confirmación de Consulta Resultados 3D, Cimentación, Placa de Anclaje y Exportación a Disco
  bool open_consulta_resultados_3d_dialog();
  bool confirm_consulta_resultados_3d_dialog();
  bool open_edicion_cimentacion_dialog(ModoElementoCimentacionModal modo, std::uint32_t element_id = 0);
  bool confirm_edicion_cimentacion_dialog();
  bool open_edicion_placa_anclaje_dialog(std::uint32_t nudo_o_placa_id = 0);
  bool confirm_edicion_placa_anclaje_dialog();
  bool open_exportacion_fichero_dialog(CategoriaExportacionFichero cat);
  bool confirm_exportacion_fichero_dialog();

  // Fase 15 (A-040 / P-16.1 / T-025): Apertura y confirmación de los Editores Avanzados de Pilares H.A., Vigas/Pórticos H.A. y Uniones Metálicas
  bool open_editor_pilar_hormigon_dialog(std::uint32_t pilar_o_barra_id = 0, std::size_t tramo_idx = 0);
  bool confirm_editor_pilar_hormigon_dialog();
  bool open_editor_viga_hormigon_dialog(std::uint32_t portico_o_barra_id = 0, std::size_t vano_idx = 0);
  bool confirm_editor_viga_hormigon_dialog();
  bool open_editor_union_metalica_dialog(std::uint32_t nudo_o_union_id = 0);
  bool confirm_editor_union_metalica_dialog();

  // Fase 15 (A-041 / P-16.2 / T-026): Gestión interactiva de proyectos `.ed3`, menú contextual 3D y cursor puntual sobre barras (`mar3dbarra_esfuerzos_en_posicion`)
  bool open_gestion_archivos_ed3_dialog();
  bool confirm_gestion_archivos_ed3_open();
  bool confirm_gestion_archivos_ed3_save();
  bool save_active_obra_ed3(const std::filesystem::path &target_path = {});
  bool save_active_obra_ed3_as(const std::filesystem::path &target_path);
  bool load_obra_ed3_from_path(const std::filesystem::path &source_path);
  const std::filesystem::path &active_ed3_file_path() const noexcept { return active_ed3_path_; }

  // Menú contextual en el lienzo 3D
  const ContextMenu3dState &context_menu_3d() const noexcept { return context_menu_3d_; }
  ContextMenu3dState &context_menu_3d_mut() noexcept { return context_menu_3d_; }
  bool open_viewport_context_menu(int screen_x, int screen_y, int viewport_w, int viewport_h);
  bool execute_context_menu_item(std::size_t index);
  void close_viewport_context_menu() noexcept { context_menu_3d_.visible = false; }

  // Cursor puntual de lectura sobre barras (`mar3dbarra_esfuerzos_en_posicion` / `consultar_cursor_barra_en_abscisa`)
  bool cursor_lectura_barra_activo() const noexcept { return cursor_lectura_barra_activo_; }
  void set_cursor_lectura_barra_activo(bool active) noexcept { cursor_lectura_barra_activo_ = active; }
  const std::optional<cad::LecturaCursorBarra3d> &last_bar_cursor_reading() const noexcept {
    return last_bar_cursor_reading_;
  }
  const std::string &bar_cursor_tooltip_text() const noexcept { return bar_cursor_tooltip_text_; }
  std::optional<cad::LecturaCursorBarra3d> query_bar_cursor_at_abscissa(
      std::uint32_t barra_id,
      double abscisa_x_m);
  std::optional<cad::LecturaCursorBarra3d> update_bar_cursor_from_viewport(
      int screen_x,
      int screen_y,
      int viewport_w,
      int viewport_h);

  // Fase 16 (A-042): Submenús desplegables del Ribbon (`SubmenuDesplegable` / `SubmenuModeless`) y Undo/Redo transaccional de Obra
  const OpenRibbonSubmenuState &open_ribbon_submenu() const noexcept { return open_ribbon_submenu_; }
  bool toggle_ribbon_submenu(std::string_view parent_command_id, int anchor_x = 120, int anchor_y = 124);
  void close_ribbon_submenu() noexcept { open_ribbon_submenu_.visible = false; }
  bool execute_ribbon_submenu_item(std::size_t index);

  void push_obra_undo_snapshot(std::string_view description);
  bool undo_last_action();
  bool redo_last_action();
  bool can_undo_action() const noexcept { return !obra_undo_snapshots_.empty(); }
  bool can_redo_action() const noexcept { return !obra_redo_snapshots_.empty(); }
  std::size_t undo_snapshot_count() const noexcept { return obra_undo_snapshots_.size(); }
  std::size_t redo_snapshot_count() const noexcept { return obra_redo_snapshots_.size(); }

  // Fase 16 (A-043, A-044, A-045): Apertura y confirmación de diálogos modales de Rejilla 3D, Pushover N2, Resistencia al Fuego y Opciones de Cimentación
  bool open_rejilla_trabajo_dialog();
  bool confirm_rejilla_trabajo_dialog();
  bool open_pushover_capacidad_dialog();
  bool confirm_pushover_capacidad_dialog();
  bool open_resistencia_fuego_dialog(std::uint32_t barra_id = 0);
  bool confirm_resistencia_fuego_dialog();
  bool open_opciones_cimentacion_dialog(std::size_t tab_index = 0);
  bool confirm_opciones_cimentacion_dialog();
  std::size_t apply_polygonal_limits_to_footings();

  // Fase 17 (A-046): Selección por Rectángulo Ventana/Captura en Lienzo 3D (`CadPicker::select_box`) y Operaciones por Lotes
  const std::vector<cad::PickHit> &selected_entities() const noexcept { return selected_entities_; }
  std::vector<cad::PickHit> &selected_entities_mut() noexcept { return selected_entities_; }
  const SelectionBoxState &selection_box_state() const noexcept { return selection_box_state_; }
  void clear_selection() noexcept;
  bool is_entity_selected(cad::EntityKind kind, std::uint32_t entity_id) const noexcept;
  std::vector<std::uint32_t> selected_entity_ids(cad::EntityKind kind) const;
  void begin_selection_box(int screen_x, int screen_y) noexcept;
  void update_selection_box(int screen_x, int screen_y) noexcept;
  std::size_t finish_selection_box(int screen_x, int screen_y, int viewport_w, int viewport_h, bool additive = false);
  std::size_t select_entities_in_box(
      double x0_px, double y0_px, double x1_px, double y1_px,
      int viewport_w, int viewport_h,
      cad::SelectionBoxMode mode = cad::SelectionBoxMode::AutoByDragDirection,
      bool additive = false);
  std::size_t delete_selected_entities();
  bool create_partial_3d_view_from_selection();
  std::string generate_selected_elements_report_text();
  std::string export_selected_elements_csv();
  bool apply_active_tool_to_current_selection();

  // Fase 17 (A-047): Apertura y confirmación de Diálogo de Propiedades de Lámina MEF y Biblioteca de Perfiles/Catálogos
  bool open_propiedades_lamina_mef_dialog(std::uint32_t lamina_id = 0);
  bool confirm_propiedades_lamina_mef_dialog();
  bool open_biblioteca_perfiles_dialog(bool focus_catalogos = false);
  bool confirm_biblioteca_perfiles_dialog();

  // Fase 17 (A-048): Reproductor de Animación Armónica en Vivo (`generar_fotograma_animacion` + `WM_TIMER`) y Gestión de Capas/Referencias
  const AnimationPlayerState &animation_player() const noexcept { return animation_player_; }
  AnimationPlayerState &animation_player_mut() noexcept { return animation_player_; }
  const cad::EscenaDeformada3d &active_animated_deformed_scene() const noexcept;
  void start_deformed_animation();
  void pause_deformed_animation() noexcept;
  void toggle_deformed_animation();
  void step_deformed_animation(double delta_phase_rad = 0.39269908169872414); ///< pi/8 rad por paso
  void advance_deformed_animation_dt(double dt_seconds);
  void set_deformed_animation_speed(double multiplier) noexcept;

  bool open_gestion_capas_referencias_dialog();
  bool confirm_gestion_capas_referencias_dialog();

  const solver::SolverSummary &last_solver_summary() const noexcept {
    return last_solver_summary_;
  }
  const codes::ResumenComprobacionObra &last_design_summary() const noexcept {
    return last_design_summary_;
  }
  const cad::EscenaDeformada3d &last_deformed_scene() const noexcept {
    return last_deformed_scene_;
  }
  const std::vector<cad::DiagramaEsfuerzoBarra3d> &
  last_bar_diagrams() const noexcept {
    return last_bar_diagrams_;
  }
  const cad::MapaIsovaloresLamina3d &last_shell_isovalues() const noexcept {
    return last_shell_isovalues_;
  }
  const std::vector<cad::VectorReaccionApoyo3d> &
  last_support_reactions() const noexcept {
    return last_support_reactions_;
  }
  const std::vector<cad::ColorAprovechamientoBarra3d> &
  last_utilization_colors() const noexcept {
    return last_utilization_colors_;
  }
  const std::vector<connections::PlacaAnclaje3d> &
  last_baseplates() const noexcept {
    return last_baseplates_;
  }
  const std::vector<connections::UnionEstructural3d> &
  last_connections() const noexcept {
    return last_connections_;
  }
  const foundation::ModeloCompletoCimentacion &
  last_foundation_model() const noexcept {
    return last_foundation_model_;
  }
  foundation::ModeloCompletoCimentacion &last_foundation_model_mut() noexcept {
    return last_foundation_model_;
  }
  const io::DocumentoListadoObra &last_report_document() const noexcept {
    return last_report_doc_;
  }
  const std::string &last_exported_payload() const noexcept {
    return last_exported_payload_;
  }

  std::string window_title() const;
  void load_default_demo_project();
  int run_headless_self_check() const;
  int run_win32_window();

private:
  void sync_status_bar() noexcept;
  std::uint32_t find_or_create_nudo_at(const core::Vec3d &pos,
                                       double tol_m = 1e-3);
  bool apply_world_point_to_active_receptor(
      const core::Vec3d &world_pt,
      const std::optional<cad::PickHit> &picked_entity = std::nullopt);
  bool close_active_polygon_receptor();

  model::Obra obra_{};
  solver::SolverSummary last_solver_summary_{};
  codes::ResumenComprobacionObra last_design_summary_{};
  cad::EscenaDeformada3d last_deformed_scene_{};
  std::vector<cad::DiagramaEsfuerzoBarra3d> last_bar_diagrams_{};
  cad::MapaIsovaloresLamina3d last_shell_isovalues_{};
  std::vector<cad::VectorReaccionApoyo3d> last_support_reactions_{};
  std::vector<cad::ColorAprovechamientoBarra3d> last_utilization_colors_{};
  std::vector<connections::PlacaAnclaje3d> last_baseplates_{};
  std::vector<connections::UnionEstructural3d> last_connections_{};
  foundation::ModeloCompletoCimentacion last_foundation_model_{};
  io::DocumentoListadoObra last_report_doc_{};
  std::string last_exported_payload_{};
  ThemePalette palette_{};
  DockingSystem docking_{};
  RibbonCatalog ribbon_{true};
  WelcomeScreenModel welcome_{};

  DialogoNuevaObra dlg_nueva_obra_{};
  AsistenteNuevaObra wizard_nueva_obra_{};
  DialogoDatosGenerales dlg_datos_generales_{};

  // Fase 14 (A-036): Instancias de diálogos modales interactivos de Nudos y Propiedades de Barras
  DialogoVinculacionExteriorNudo dlg_vinc_ext_nudo_{};
  DialogoVinculacionInteriorNudo dlg_vinc_int_nudo_{};
  DialogoDescribirPerfilBarra dlg_describir_barra_{};
  DialogoDisposicionBarra dlg_disposicion_barra_{};
  DialogoPandeoBarra dlg_pandeo_barra_{};
  DialogoPandeoLateralBarra dlg_pandeo_lateral_barra_{};
  DialogoFlechaLimiteBarra dlg_flecha_barra_{};
  DialogoEmpotramientoBarra dlg_empotramiento_barra_{};

  // Fase 14 (A-037): Instancias de diálogos modales interactivos de Cargas
  DialogoCargaNudo dlg_carga_nudo_{};
  DialogoCargaBarra dlg_carga_barra_{};
  DialogoCargaSuperficialPanyo dlg_carga_panyo_{};
  DialogoCargaLamina dlg_carga_lamina_{};

  // Fase 14 (A-038): Instancia del diálogo modal del Generador de Pórticos (`ed3genport`)
  DialogoGeneradorPorticos dlg_generador_porticos_{};

  // Fase 14 (A-039): Instancias de diálogos modales de Consulta 3D, Cimentación, Placa de Anclaje y Exportación a Disco
  DialogoConsultaResultados3d dlg_consulta_resultados_3d_{};
  DialogoEdicionElementoCimentacion dlg_edicion_cimentacion_{};
  DialogoEdicionPlacaAnclaje dlg_edicion_placa_anclaje_{};
  DialogoExportacionFichero dlg_exportacion_fichero_{};

  // Fase 15 (A-040 / A-041): Instancias de diálogos modales de Editores H.A./Uniones, Gestión `.ed3`, Menú Contextual y Cursor de Barras
  DialogoEditorPilarHormigon dlg_editor_pilar_hormigon_{};
  DialogoEditorVigaPorticoHormigon dlg_editor_viga_hormigon_{};
  DialogoEditorUnionMetalica dlg_editor_union_metalica_{};
  DialogoGestionArchivosEd3 dlg_gestion_archivos_ed3_{};
  std::filesystem::path active_ed3_path_{};
  ContextMenu3dState context_menu_3d_{};
  bool cursor_lectura_barra_activo_{false};
  std::optional<cad::LecturaCursorBarra3d> last_bar_cursor_reading_{};
  std::string bar_cursor_tooltip_text_{};

  // Fase 16 (A-042 a A-045): Instancias de Submenú del Ribbon, Pila de Instantáneas Undo/Redo y Diálogos de Rejilla, Pushover, Fuego y Cimentación
  struct ObraBinarySnapshot {
    std::string description;
    std::vector<std::uint8_t> payload;
  };
  OpenRibbonSubmenuState open_ribbon_submenu_{};
  std::vector<ObraBinarySnapshot> obra_undo_snapshots_{};
  std::vector<ObraBinarySnapshot> obra_redo_snapshots_{};
  DialogoRejillaTrabajo dlg_rejilla_trabajo_{};
  DialogoPushoverCapacidad dlg_pushover_capacidad_{};
  DialogoResistenciaFuego dlg_resistencia_fuego_{};
  DialogoOpcionesCimentacion dlg_opciones_cimentacion_{};

  // Fase 17 (A-046, A-047, A-048): Selección por Ventana/Captura, Diálogos de Láminas MEF y Biblioteca de Perfiles, Animación en Vivo y Capas/Referencias
  std::vector<cad::PickHit> selected_entities_{};
  SelectionBoxState selection_box_state_{};
  DialogoPropiedadesLaminaMef dlg_propiedades_lamina_mef_{};
  DialogoBibliotecaPerfiles dlg_biblioteca_perfiles_{};
  DialogoGestionCapasReferencias dlg_gestion_capas_referencias_{};
  ConfiguracionReferenciasLienzo3d referencias_lienzo_3d_{};
  AnimationPlayerState animation_player_{};
  cad::EscenaDeformada3d base_deformed_scene_for_anim_{};

  // Fase 18 (A-049, A-050, A-051): Etiquetas proyectadas 2D/3D, Diálogo de Niveles/Plantas, Tirantes/Rótulas y Compositor de Planos
  mutable std::vector<ProjectedViewportLabel2d> last_projected_viewport_labels_{};
  DialogoNivelesPlantas dlg_niveles_plantas_{};
  DialogoCuadrosTirantesRotulas dlg_cuadros_tirantes_rotulas_{};
  DialogoCompositorPlanosObra dlg_compositor_planos_obra_{};

  // Fase 19 (A-052, A-053, A-054): Diálogos Modales de Ventanas 2D/3D MDI, Piezas/Agrupaciones/Flecha y Configurador de Listados por Capítulos
  DialogoGestionVistasMdi dlg_gestion_vistas_mdi_{};
  DialogoPiezasAgrupacionesFlecha dlg_piezas_agrupaciones_flecha_{};
  DialogoConfiguradorListadosObra dlg_configurador_listados_obra_{};

  // Fase 20 (A-055, A-056, A-057): Diálogos Modales de Diafragmas/Ligaduras, Comprobación por Barra y BIMserver.center
  DialogoDiafragmasYLigaduras dlg_diafragmas_y_ligaduras_{};
  DialogoComprobacionBarraDetallada dlg_comprobacion_barra_detallada_{};
  DialogoBimServerCenter dlg_bim_server_center_{};

  // Fase 21 (A-058, A-059, A-060): Diálogos Modales de Hipótesis/Combinaciones, Plantillas DXF/Escalas de Cargas y Análisis Modal/Pandeo Global
  DialogoHipotesisYCombinaciones dlg_hipotesis_y_combinaciones_{};
  DialogoPlantillasDxfYEscalasCargas dlg_plantillas_dxf_y_escalas_cargas_{};
  DialogoAnalisisModalYPandeoGlobal dlg_analisis_modal_y_pandeo_global_{};

  // Fase 22 (A-061, A-062, A-063): Diálogos Modales de Análisis No Lineal/Pandeo por Barras, Visor de Incidencias/Empresillado y Opciones de Uniones + Encepados/Pilotes
  DialogoAnalisisNoLinealYPandeoBarras dlg_analisis_no_lineal_y_pandeo_barras_{};
  DialogoVisorIncidenciasYEmpresillado dlg_visor_incidencias_y_empresillado_{};
  DialogoOpcionesUnionesYEncepadosPilotes dlg_opciones_uniones_y_encepados_pilotes_{};

  // Fase 23 (A-065 y A-066): Asistentes Globales de Viento 3D/Orografía y Nieve 3D/Ventisqueros/Hielo/Municipio
  DialogoGeneradorViento3dYOrografia dlg_generador_viento_3d_{};
  DialogoGeneradorNieveHieloMunicipio3d dlg_generador_nieve_hielo_municipio_3d_{};

  // Fase 24 (A-067): Forjados Colaborantes, Steel Joists y Vigas Mixtas con Pernos Conectores
  DialogoForjadosMixtosJoistsYVigasMixtas dlg_forjados_mixtos_y_vigas_{};

  cad::MdiViewManager mdi_manager_{};
  cad::CadPicker picker_{};
  cad::SnapEngine snap_engine_{};
  cad::DimensionSystem dimensions_{};
  cad::DxfTemplate dxf_template_{};
  cad::SceneTessellator scene_tessellator_{};

  ActiveModalDialog active_modal_{ActiveModalDialog::None};
  std::string active_receptor_id_;
  std::string status_bar_text_;
  InteractiveDrawingState drawing_state_{};

  std::vector<RibbonTabSpec> estructura_tabs_;
  std::vector<std::string> cimentacion_groups_;
};

} // namespace cypeclon::gui
