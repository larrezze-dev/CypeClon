#include "cad/cad_engine.hpp"
#include "gui/app_window.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>

namespace {

void check_p14(bool cond, const char* expr, const char* file, int line) {
    if (!cond) {
        std::cerr << "[FAIL Phase 14] " << file << ":" << line << " -> " << expr << "\n";
        std::exit(1);
    }
}

#define TEST_P14_ASSERT(expr) check_p14((expr), #expr, __FILE__, __LINE__)

} // namespace

void run_interactive_cad_phase14_tests() {
    using namespace cypeclon;

    // 1. Flujo completo desde Pantalla de Bienvenida -> Nueva Obra -> Asistente (Obra vacía) -> Datos Generales -> Terminar
    gui::AppWindow app;
    TEST_P14_ASSERT(!app.obra().abierta());
    TEST_P14_ASSERT(app.execute_command("Archivo_Nuevo"));
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::NuevaObraClave);
    app.dlg_nueva_obra().set_nombre_fichero("ObraInteractiva3D");
    TEST_P14_ASSERT(app.confirm_dialogo_nueva_obra());
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::AsistenteNuevaObra);
    app.wizard_nueva_obra().set_modo_seleccionado(gui::ModoCreacionNuevaObra::ObraVacia);
    TEST_P14_ASSERT(app.confirm_asistente_nueva_obra());
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::DatosGenerales);
    TEST_P14_ASSERT(app.confirm_dialogo_datos_generales());
    TEST_P14_ASSERT(app.obra().abierta());
    TEST_P14_ASSERT(app.obra().estructura().nudos.empty());
    TEST_P14_ASSERT(app.obra().estructura().barras.empty());

    // 2. Nudos: Nudo_Nuevo (clic en el lienzo 3D OpenGL e introducción exacta de coordenadas X,Y,Z), Nudo_Mover y Nudo_Borrar
    TEST_P14_ASSERT(app.execute_command("Nudo_Nuevo"));
    TEST_P14_ASSERT(app.active_receptor_id() == "Nudo_Nuevo");

    // Introducir primer nudo con clic de ratón en el viewport OpenGL (intersección rayo-plano Z = 0.0 m)
    const int vw = 1200;
    const int vh = 800;
    const auto snap_center = app.update_viewport_cursor(vw / 2, vh / 2, vw, vh);
    TEST_P14_ASSERT(std::abs(snap_center.world_pos.z) < 1e-6);
    TEST_P14_ASSERT(app.handle_viewport_left_click(vw / 2, vh / 2, vw, vh));
    TEST_P14_ASSERT(app.obra().estructura().nudos.size() == 1);

    // Mover Nudo 1 con Nudo_Mover (1.er clic origen -> 2.º paso por coordenadas exactas o incremento relativo)
    TEST_P14_ASSERT(app.execute_command("Nudo_Mover"));
    TEST_P14_ASSERT(app.active_receptor_id() == "Nudo_Mover");
    TEST_P14_ASSERT(app.handle_viewport_left_click(vw / 2, vh / 2, vw, vh)); // Selecciona Nudo 1 en el centro
    TEST_P14_ASSERT(app.drawing_state().has_step1_point);
    TEST_P14_ASSERT(app.drawing_state().step1_nudo_id == 1);
    TEST_P14_ASSERT(app.apply_exact_coordinate_input({0.0, 0.0, 0.0}, false));
    TEST_P14_ASSERT(!app.drawing_state().has_step1_point);
    TEST_P14_ASSERT((app.obra().find_nudo(1)->pos - core::Vec3d{0.0, 0.0, 0.0}).norm() < 1e-6);

    // Añadir un nudo temporal y borrarlo con Nudo_Borrar haciendo clic sobre él en pantalla
    TEST_P14_ASSERT(app.execute_command("Nudo_Nuevo"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("10.0, 10.0, 0.0"));
    TEST_P14_ASSERT(app.obra().estructura().nudos.size() == 2);
    const auto* av = app.mdi_manager().active_view();
    TEST_P14_ASSERT(av != nullptr);
    const core::Vec3d scr_n2 = av->camera.world_to_screen({10.0, 10.0, 0.0}, vw, vh);
    TEST_P14_ASSERT(app.execute_command("Nudo_Borrar"));
    TEST_P14_ASSERT(app.handle_viewport_left_click(
        static_cast<int>(std::round(scr_n2.x)),
        static_cast<int>(std::round(scr_n2.y)),
        vw, vh));
    TEST_P14_ASSERT(app.obra().estructura().nudos.size() == 1);

    // 3. Barras: Barra_Nueva (2 pasos con línea guía rubber-band, encadenamiento continuo y entrada exacta/relativa) y Barra_Borrar
    app.drawing_state().active_bar_profile = "HEB 200";
    app.drawing_state().active_bar_material = "S275";
    TEST_P14_ASSERT(app.execute_command("Barra_Nueva"));
    TEST_P14_ASSERT(app.active_receptor_id() == "Barra_Nueva");

    // 1.er paso: capturar el Nudo 1 existente en (0, 0, 0) haciendo clic en su proyección de pantalla
    const core::Vec3d scr_n1 = av->camera.world_to_screen({0.0, 0.0, 0.0}, vw, vh);
    const auto snap_n1 = app.update_viewport_cursor(
        static_cast<int>(std::round(scr_n1.x)),
        static_cast<int>(std::round(scr_n1.y)),
        vw, vh);
    TEST_P14_ASSERT(snap_n1.hit && snap_n1.type == cad::SnapType::Extremo);
    TEST_P14_ASSERT(app.handle_viewport_left_click(
        static_cast<int>(std::round(scr_n1.x)),
        static_cast<int>(std::round(scr_n1.y)),
        vw, vh));
    TEST_P14_ASSERT(app.drawing_state().has_step1_point);
    TEST_P14_ASSERT(app.drawing_state().step1_nudo_id == 1);

    // Movimiento del ratón actualiza la longitud rubber-band en tiempo real
    app.update_viewport_cursor(vw / 2 + 120, vh / 2 - 80, vw, vh);
    TEST_P14_ASSERT(app.drawing_state().rubber_band_length_m > 0.1);

    // 2.º paso mediante incremento relativo "@0.0, 0.0, 4.0" -> crea pilar de (0,0,0) a (0,0,4) y encadena desde (0,0,4)
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("@0.0, 0.0, 4.0"));
    TEST_P14_ASSERT(app.obra().estructura().barras.size() == 1);
    TEST_P14_ASSERT(app.drawing_state().has_step1_point);
    TEST_P14_ASSERT((app.drawing_state().step1_world_pos - core::Vec3d{0.0, 0.0, 4.0}).norm() < 1e-6);

    // Siguiente eslabón de la cadena continua: viga dintel hasta (6.0, 0.0, 4.0) usando el diálogo modal CoordenadasExactas
    app.drawing_state().active_bar_profile = "IPE 240";
    app.set_active_modal_dialog(gui::ActiveModalDialog::CoordenadasExactas);
    app.drawing_state().coord_input_relative = false;
    app.drawing_state().coord_input_x_m = 6.0;
    app.drawing_state().coord_input_y_m = 0.0;
    app.drawing_state().coord_input_z_m = 4.0;
    TEST_P14_ASSERT(app.confirm_exact_coordinates_dialog());
    TEST_P14_ASSERT(app.obra().estructura().barras.size() == 2);

    // Siguiente eslabón de la cadena continua: pilar derecho bajando a (6.0, 0.0, 0.0)
    app.drawing_state().active_bar_profile = "HEB 200";
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("6.0, 0.0, 0.0"));
    TEST_P14_ASSERT(app.obra().estructura().barras.size() == 3);

    // Cortar el encadenamiento continuo con clic derecho
    TEST_P14_ASSERT(app.handle_viewport_right_click());
    TEST_P14_ASSERT(!app.drawing_state().has_step1_point);

    // Añadir una barra auxiliar y borrarla con Barra_Borrar
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("0.0, 0.0, 0.0"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("6.0, 0.0, 0.0"));
    TEST_P14_ASSERT(app.obra().estructura().barras.size() == 4);
    const core::Vec3d scr_mid_b4 = av->camera.world_to_screen({3.0, 0.0, 0.0}, vw, vh);
    TEST_P14_ASSERT(app.execute_command("Barra_Borrar"));
    TEST_P14_ASSERT(app.handle_viewport_left_click(
        static_cast<int>(std::round(scr_mid_b4.x)),
        static_cast<int>(std::round(scr_mid_b4.y)),
        vw, vh));
    TEST_P14_ASSERT(app.obra().estructura().barras.size() == 3);

    // 4. Láminas y Paños: introducción poligonal multiclic y cierre con clic derecho o primer vértice, y borrado
    TEST_P14_ASSERT(app.execute_command("Lamina_Nueva"));
    TEST_P14_ASSERT(app.active_receptor_id() == "lamef_nueva_lamina");
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("0.0, 0.0, 0.0"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("6.0, 0.0, 0.0"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("6.0, 5.0, 0.0"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("0.0, 5.0, 0.0"));
    TEST_P14_ASSERT(app.drawing_state().polygon_vertices.size() == 4);
    // Cerrar polígono con clic derecho
    TEST_P14_ASSERT(app.handle_viewport_right_click());
    TEST_P14_ASSERT(app.obra().estructura().laminas.size() == 1);
    TEST_P14_ASSERT(app.drawing_state().polygon_vertices.empty());

    // Introducir Paño de carga cerrando sobre el primer vértice
    TEST_P14_ASSERT(app.execute_command("Panyo_Nuevo"));
    TEST_P14_ASSERT(app.active_receptor_id() == "nuevo_panyo");
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("0.0, 0.0, 4.0"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("6.0, 0.0, 4.0"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("6.0, 5.0, 4.0"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("0.0, 5.0, 4.0"));
    // Clic sobre el primer vértice (0, 0, 4) cierra el paño automáticamente
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("0.0, 0.0, 4.0"));
    TEST_P14_ASSERT(app.obra().estructura().panyos.size() == 1);

    // Borrar lámina y paño con Lamina_Borrar y Panyo_Borrar
    TEST_P14_ASSERT(app.execute_command("Lamina_Borrar"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("3.0, 2.5, 0.0"));
    TEST_P14_ASSERT(app.obra().estructura().laminas.empty());

    TEST_P14_ASSERT(app.execute_command("Panyo_Borrar"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("3.0, 2.5, 4.0"));
    TEST_P14_ASSERT(app.obra().estructura().panyos.empty());

    // 5. Solapa Cimentación: nuevo_zapata_horm_arm, nuevo_zapata_horm_masa, nuevo_encepado, nuevo_viga_atado / nuevo_viga_centradora
    app.switch_solapa(model::SolapaActiva::Cimentacion);
    TEST_P14_ASSERT(app.active_solapa() == model::SolapaActiva::Cimentacion);

    // Crear zapata H.A. en el arranque (0, 0, 0)
    TEST_P14_ASSERT(app.execute_command("nuevo_zapata_horm_arm"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("0.0, 0.0, 0.0"));
    TEST_P14_ASSERT(app.last_foundation_model().zapatas.size() == 1);

    // Crear zapata H.M. en el arranque (6, 0, 0)
    TEST_P14_ASSERT(app.execute_command("nuevo_zapata_horm_masa"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("6.0, 0.0, 0.0"));
    TEST_P14_ASSERT(app.last_foundation_model().zapatas.size() == 2);

    // Crear encepado en un nuevo apoyo (0, 5, 0)
    TEST_P14_ASSERT(app.execute_command("nuevo_encepado"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("0.0, 5.0, 0.0"));
    TEST_P14_ASSERT(app.last_foundation_model().encepados.size() == 1);

    // Crear viga de atado entre los arranques (0,0,0) y (6,0,0) y viga centradora entre (0,0,0) y (0,5,0)
    TEST_P14_ASSERT(app.execute_command("nuevo_viga_atado"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("0.0, 0.0, 0.0"));
    TEST_P14_ASSERT(app.drawing_state().has_step1_point);
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("6.0, 0.0, 0.0"));
    TEST_P14_ASSERT(app.last_foundation_model().vigas.size() == 1);

    TEST_P14_ASSERT(app.execute_command("nuevo_viga_centradora"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("0.0, 0.0, 0.0"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("0.0, 5.0, 0.0"));
    TEST_P14_ASSERT(app.last_foundation_model().vigas.size() == 2);

    // 6. Fase 14 (A-036 / P-15.2 / T-021): Diálogos Modales Interactivos de Nudos y Propiedades de Barras
    app.switch_solapa(model::SolapaActiva::Estructura);
    TEST_P14_ASSERT(app.active_solapa() == model::SolapaActiva::Estructura);

    // 6.1 Nudo_Describir_Vinc_Ext: clic sobre Nudo 1 en (0, 0, 0) abre el modal NudoVinculacionExterior
    TEST_P14_ASSERT(app.execute_command("Nudo_Describir_Vinc_Ext"));
    TEST_P14_ASSERT(app.active_receptor_id() == "Nudo_Describir_Vinc_Ext");
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("0.0, 0.0, 0.0"));
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::NudoVinculacionExterior);
    TEST_P14_ASSERT(!app.dlg_vinc_ext_nudo().target_nudo_ids().empty());
    TEST_P14_ASSERT(app.dlg_vinc_ext_nudo().target_nudo_ids().front() == 1);

    // Probar selección de ApoyoElastico con constantes Kx, Ky, Kz, Ktx, Kty, Ktz y desplazamientos prescritos
    app.dlg_vinc_ext_nudo().set_tipo(model::VinculacionExterior::ApoyoElastico);
    app.dlg_vinc_ext_nudo().datos_mut().kx_kn_m = 25000.0;
    app.dlg_vinc_ext_nudo().datos_mut().ky_kn_m = 25000.0;
    app.dlg_vinc_ext_nudo().datos_mut().kz_kn_m = 50000.0;
    app.dlg_vinc_ext_nudo().datos_mut().ktx_knm_rad = 12000.0;
    app.dlg_vinc_ext_nudo().datos_mut().kty_knm_rad = 15000.0;
    app.dlg_vinc_ext_nudo().datos_mut().ktz_knm_rad = 10000.0;
    app.dlg_vinc_ext_nudo().datos_mut().desp_prescrito_m = {0.0, 0.0, -0.005};
    TEST_P14_ASSERT(app.confirm_nudo_vinc_ext_dialog());
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::None);
    TEST_P14_ASSERT(app.obra().find_nudo(1)->vinc_ext == model::VinculacionExterior::ApoyoElastico);
    TEST_P14_ASSERT(std::abs(app.obra().find_nudo(1)->vinc_ext_datos.kz_kn_m - 50000.0) < 1e-6);
    TEST_P14_ASSERT(std::abs(app.obra().find_nudo(1)->vinc_ext_datos.desp_prescrito_m.z + 0.005) < 1e-6);

    // 6.2 Nudo_Describir_Vinc_Int: clic sobre el nudo superior (0, 0, 4) abre el modal NudoVinculacionInterior
    TEST_P14_ASSERT(app.execute_command("Nudo_Describir_Vinc_Int"));
    TEST_P14_ASSERT(app.active_receptor_id() == "Nudo_Describir_Vinc_Int");
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("0.0, 0.0, 4.0"));
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::NudoVinculacionInterior);
    app.dlg_vinc_int_nudo().set_tipo(model::TipoVinculacionInterior::ParcialmenteEmpotrado);
    app.dlg_vinc_int_nudo().set_grado_empotramiento(0.65);
    app.dlg_vinc_int_nudo().set_radio_dimension_finita_m(0.18);
    TEST_P14_ASSERT(app.confirm_nudo_vinc_int_dialog());
    const std::uint32_t nudo_sup_id = app.dlg_vinc_int_nudo().target_nudo_ids().front();
    TEST_P14_ASSERT(app.obra().find_nudo(nudo_sup_id)->tipo_vinc_int == model::TipoVinculacionInterior::ParcialmenteEmpotrado);
    TEST_P14_ASSERT(std::abs(app.obra().find_nudo(nudo_sup_id)->grado_empotramiento_interior - 0.65) < 1e-6);
    TEST_P14_ASSERT(std::abs(app.obra().find_nudo(nudo_sup_id)->radio_dimension_finita_m - 0.18) < 1e-6);

    // 6.3 Barra_Describir / Barra_DescribirMaterial: clic sobre la viga dintel en (3.0, 0.0, 4.0) abre BarraDescribirPerfil
    TEST_P14_ASSERT(app.execute_command("Barra_Describir"));
    TEST_P14_ASSERT(app.active_receptor_id() == "Barra_Describir");
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("3.0, 0.0, 4.0"));
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::BarraDescribirPerfil);
    const std::uint32_t viga_id = app.dlg_describir_barra().target_barra_ids().front();

    // Probar cambio de familia, serie, perfil, material, disposición compuesta y cartelas en extremos
    app.dlg_describir_barra().seleccionar_familia(app.obra(), model::FamiliaMaterialPerfil::Madera);
    TEST_P14_ASSERT(!app.dlg_describir_barra().list_available_series(app.obra()).empty());
    app.dlg_describir_barra().seleccionar_familia(app.obra(), model::FamiliaMaterialPerfil::Aluminio);
    TEST_P14_ASSERT(!app.dlg_describir_barra().list_available_series(app.obra()).empty());
    app.dlg_describir_barra().seleccionar_familia(app.obra(), model::FamiliaMaterialPerfil::AceroConformado);
    TEST_P14_ASSERT(!app.dlg_describir_barra().list_available_series(app.obra()).empty());
    app.dlg_describir_barra().seleccionar_familia(app.obra(), model::FamiliaMaterialPerfil::AceroLaminado);
    app.dlg_describir_barra().seleccionar_serie(app.obra(), "IPE");
    app.dlg_describir_barra().seleccionar_perfil(app.obra(), "IPE 360");
    app.dlg_describir_barra().seleccionar_material("S355");
    app.dlg_describir_barra().set_disposicion_compuesta(model::DisposicionCompuestaPerfil::DobleEnCajonSoldado);
    app.dlg_describir_barra().cartelas_mut().activa_ini = true;
    app.dlg_describir_barra().cartelas_mut().activa_fin = true;
    app.dlg_describir_barra().cartelas_mut().longitud_ini_m = 1.50;
    app.dlg_describir_barra().cartelas_mut().canto_adicional_ini_mm = 250.0;
    TEST_P14_ASSERT(app.confirm_barra_describir_dialog());
    TEST_P14_ASSERT(app.obra().find_barra(viga_id)->perfil == "IPE 360");
    TEST_P14_ASSERT(app.obra().find_barra(viga_id)->material == "S355");
    TEST_P14_ASSERT(app.obra().find_barra(viga_id)->disposicion.disposicion_compuesta ==
                    model::DisposicionCompuestaPerfil::DobleEnCajonSoldado);
    TEST_P14_ASSERT(app.obra().find_barra(viga_id)->disposicion.cartelas.activa_ini);
    TEST_P14_ASSERT(app.drawing_state().active_bar_profile == "IPE 360");
    TEST_P14_ASSERT(app.drawing_state().active_bar_material == "S355");

    // 6.4 Barra_DescribirEnrase (Disposición): giro theta, 9 puntos de ajuste + CDG y excentricidades (dy, dz)
    TEST_P14_ASSERT(app.execute_command("Barra_DescribirEnrase"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("3.0, 0.0, 4.0"));
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::BarraDisposicion);
    app.dlg_disposicion_barra().set_angulo_giro_deg(90.0);
    app.dlg_disposicion_barra().set_punto_ajuste(model::PuntoAjusteSeccion::SuperiorCentro);
    app.dlg_disposicion_barra().disposicion_mut().desp_y_ini_m = 0.025;
    app.dlg_disposicion_barra().disposicion_mut().desp_z_ini_m = -0.050;
    app.dlg_disposicion_barra().disposicion_mut().desp_y_fin_m = 0.025;
    app.dlg_disposicion_barra().disposicion_mut().desp_z_fin_m = -0.050;
    TEST_P14_ASSERT(app.confirm_barra_disposicion_dialog());
    TEST_P14_ASSERT(std::abs(core::rad_to_deg(app.obra().find_barra(viga_id)->angulo_giro_rad) - 90.0) < 1e-6);
    TEST_P14_ASSERT(app.obra().find_barra(viga_id)->disposicion.punto_ajuste == model::PuntoAjusteSeccion::SuperiorCentro);
    TEST_P14_ASSERT(std::abs(app.obra().find_barra(viga_id)->disposicion.desp_z_ini_m + 0.050) < 1e-6);

    // 6.5 Barra_Pandeo: edición de beta_xy, beta_xz / Lk y cálculo automático traslacional/intraslacional
    TEST_P14_ASSERT(app.execute_command("Barra_Pandeo"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("0.0, 0.0, 2.0")); // Pilar izquierdo en (0,0,0)->(0,0,4)
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::BarraPandeo);
    const std::uint32_t pilar_id = app.dlg_pandeo_barra().target_barra_ids().front();
    app.dlg_pandeo_barra().calcular_automatico(app.obra_mut(), true, false);
    TEST_P14_ASSERT(app.dlg_pandeo_barra().datos().beta_xy > 0.5);
    app.dlg_pandeo_barra().datos_mut().modo_xy = model::ModoCalculoPandeo::CoeficienteBetaUsuario;
    app.dlg_pandeo_barra().datos_mut().beta_xy = 0.85;
    app.dlg_pandeo_barra().datos_mut().modo_xz = model::ModoCalculoPandeo::LongitudEfectivaLkUsuario;
    app.dlg_pandeo_barra().datos_mut().lk_xz_m = 5.20;
    TEST_P14_ASSERT(app.confirm_barra_pandeo_dialog());
    TEST_P14_ASSERT(std::abs(app.obra().find_barra(pilar_id)->pandeo.beta_xy - 0.85) < 1e-6);
    TEST_P14_ASSERT(std::abs(app.obra().find_barra(pilar_id)->pandeo.lk_xz_m - 5.20) < 1e-6);

    // 6.6 Barra_Pandeo_Lateral: edición de beta_LT / Lc para ala superior e inferior y factor C1
    TEST_P14_ASSERT(app.execute_command("Barra_Pandeo_Lateral"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("3.0, 0.0, 4.0"));
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::BarraPandeoLateral);
    app.dlg_pandeo_lateral_barra().datos_mut().beta_lt_ala_sup = 0.50;
    app.dlg_pandeo_lateral_barra().datos_mut().lc_ala_sup_m = 1.50;
    app.dlg_pandeo_lateral_barra().datos_mut().beta_lt_ala_inf = 1.00;
    app.dlg_pandeo_lateral_barra().datos_mut().calcular_c1_automatico = false;
    app.dlg_pandeo_lateral_barra().datos_mut().coeficiente_c1 = 1.36;
    TEST_P14_ASSERT(app.confirm_barra_pandeo_lateral_dialog());
    TEST_P14_ASSERT(std::abs(app.obra().find_barra(viga_id)->pandeo_lateral.lc_ala_sup_m - 1.50) < 1e-6);
    TEST_P14_ASSERT(std::abs(app.obra().find_barra(viga_id)->pandeo_lateral.coeficiente_c1 - 1.36) < 1e-6);

    // 6.7 Barra_Flecha_Limite: límites relativos L/N, absolutos mm y medición secante/tangente
    TEST_P14_ASSERT(app.execute_command("Barra_Flecha_Limite"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("3.0, 0.0, 4.0"));
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::BarraFlechaLimite);
    app.dlg_flecha_barra().datos_mut().tipo_medicion = model::TipoMedicionFlecha::TangenteExtremoInicial;
    app.dlg_flecha_barra().datos_mut().flecha_instantanea_sobrecarga.divisor_relativo_l_n = 400.0;
    app.dlg_flecha_barra().datos_mut().flecha_activa.divisor_relativo_l_n = 500.0;
    app.dlg_flecha_barra().datos_mut().flecha_activa.limite_absoluto_mm = 12.0;
    app.dlg_flecha_barra().datos_mut().flecha_total_plazo_infinito.divisor_relativo_l_n = 300.0;
    TEST_P14_ASSERT(app.confirm_barra_flecha_dialog());
    TEST_P14_ASSERT(app.obra().find_barra(viga_id)->flecha.tipo_medicion ==
                    model::TipoMedicionFlecha::TangenteExtremoInicial);
    TEST_P14_ASSERT(std::abs(app.obra().find_barra(viga_id)->flecha.flecha_activa.divisor_relativo_l_n - 500.0) < 1e-6);
    TEST_P14_ASSERT(std::abs(app.obra().find_barra(viga_id)->flecha.flecha_activa.limite_absoluto_mm - 12.0) < 1e-6);

    // 6.8 Barra_Articular y Barra_Empotramiento_Extremos_Pieza: coeficientes 0 <= e <= 1 y rigideces rotacionales K_theta
    TEST_P14_ASSERT(app.execute_command("Barra_Empotramiento_Extremos_Pieza"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("3.0, 0.0, 4.0"));
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::BarraEmpotramiento);
    app.dlg_empotramiento_barra().datos_mut().emp_xy_ini = 0.50;
    app.dlg_empotramiento_barra().datos_mut().emp_xz_ini = 0.75;
    app.dlg_empotramiento_barra().datos_mut().emp_xy_fin = 0.00;
    app.dlg_empotramiento_barra().datos_mut().emp_xz_fin = 0.00;
    app.dlg_empotramiento_barra().datos_mut().usar_rigidez_rotacional_ini = true;
    app.dlg_empotramiento_barra().datos_mut().k_rot_xz_ini_knm_rad = 18500.0;
    TEST_P14_ASSERT(app.confirm_barra_empotramiento_dialog());
    TEST_P14_ASSERT(std::abs(app.obra().find_barra(viga_id)->empotramiento.emp_xz_ini - 0.75) < 1e-6);
    TEST_P14_ASSERT(std::abs(app.obra().find_barra(viga_id)->empotramiento.emp_xz_fin - 0.00) < 1e-6);
    TEST_P14_ASSERT(app.obra().find_barra(viga_id)->empotramiento.usar_rigidez_rotacional_ini);
    TEST_P14_ASSERT(std::abs(app.obra().find_barra(viga_id)->empotramiento.k_rot_xz_ini_knm_rad - 18500.0) < 1e-6);
}
