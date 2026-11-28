#include "cad/cad_engine.hpp"
#include "gui/app_window.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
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

    // 7. Fase 14 (A-037 / P-15.3 / T-022): Diálogos Modales Interactivos de Cargas en Nudos, Barras, Paños y Láminas
    // Asegurar hipótesis adicionales Q1, V1, N1, T1 además de PP en la obra
    const std::uint32_t hip_q_id = app.obra_mut().add_hipotesis_carga("Q1", "Sobrecarga de uso", 2);
    const std::uint32_t hip_v_id = app.obra_mut().add_hipotesis_carga("V1", "Viento", 3);
    const std::uint32_t hip_t_id = app.obra_mut().add_hipotesis_carga("T1", "Temperatura", 6);
    TEST_P14_ASSERT(!gui::DialogoCargaNudo::list_hipotesis_labels(app.obra()).empty());

    // 7.1 Cargas en Nudos: Carga_nudo_nueva_carga, Carga_nudo_editar_carga, Carga_nudo_desp_y_giros_prescritos,
    //     Editar_hipotesis_carga_nudo y Carga_nudo_borrar_carga
    TEST_P14_ASSERT(app.execute_command("Carga_nudo_nueva_carga"));
    TEST_P14_ASSERT(app.active_receptor_id() == "Carga_nudo_nueva_carga");
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("0.0, 0.0, 4.0")); // Nudo superior izquierdo
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::CargaNudo);
    app.dlg_carga_nudo().seleccionar_hipotesis_por_codigo(app.obra(), "Q1");
    app.dlg_carga_nudo().set_fuerzas_kn({12.5, -4.0, -35.0});
    app.dlg_carga_nudo().set_momentos_knm({0.0, 18.0, 0.0});
    TEST_P14_ASSERT(app.confirm_carga_nudo_dialog());
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::None);
    TEST_P14_ASSERT(app.obra().estructura().cargas_nudos.size() == 1);
    TEST_P14_ASSERT(app.obra().estructura().cargas_nudos.front().hipotesis_id == hip_q_id);
    TEST_P14_ASSERT(std::abs(app.obra().estructura().cargas_nudos.front().fuerzas_kn.z + 35.0) < 1e-6);
    TEST_P14_ASSERT(std::abs(app.obra().estructura().cargas_nudos.front().momentos_knm.y - 18.0) < 1e-6);

    // Editar carga en nudo (Carga_nudo_editar_carga)
    TEST_P14_ASSERT(app.execute_command("Carga_nudo_editar_carga"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("0.0, 0.0, 4.0"));
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::CargaNudo);
    app.dlg_carga_nudo().set_fuerzas_kn({15.0, -4.0, -48.0});
    TEST_P14_ASSERT(app.confirm_carga_nudo_dialog());
    TEST_P14_ASSERT(app.obra().estructura().cargas_nudos.size() == 1);
    TEST_P14_ASSERT(std::abs(app.obra().estructura().cargas_nudos.front().fuerzas_kn.z + 48.0) < 1e-6);

    // Desplazamientos y giros prescritos por hipótesis (Carga_nudo_desp_y_giros_prescritos)
    TEST_P14_ASSERT(app.execute_command("Carga_nudo_desp_y_giros_prescritos"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("0.0, 0.0, 4.0"));
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::CargaNudo);
    TEST_P14_ASSERT(app.dlg_carga_nudo().tiene_desplazamiento_prescrito());
    app.dlg_carga_nudo().set_desp_prescrito_m({0.012, 0.0, -0.008});
    app.dlg_carga_nudo().set_giro_prescrito_rad({0.0, 0.0025, 0.0});
    TEST_P14_ASSERT(app.confirm_carga_nudo_dialog());
    TEST_P14_ASSERT(app.obra().estructura().cargas_nudos.front().tiene_desplazamiento_prescrito);
    TEST_P14_ASSERT(std::abs(app.obra().estructura().cargas_nudos.front().desp_prescrito_m.x - 0.012) < 1e-6);
    TEST_P14_ASSERT(std::abs(app.obra().estructura().cargas_nudos.front().giro_prescrito_rad.y - 0.0025) < 1e-6);

    // Cambiar hipótesis de carga en nudo (Editar_hipotesis_carga_nudo)
    TEST_P14_ASSERT(app.execute_command("Editar_hipotesis_carga_nudo"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("0.0, 0.0, 4.0"));
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::CargaNudo);
    app.dlg_carga_nudo().set_hipotesis_id(hip_v_id);
    TEST_P14_ASSERT(app.confirm_carga_nudo_dialog());
    TEST_P14_ASSERT(app.obra().estructura().cargas_nudos.front().hipotesis_id == hip_v_id);

    // Borrar carga en nudo (Carga_nudo_borrar_carga)
    TEST_P14_ASSERT(app.execute_command("Carga_nudo_borrar_carga"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("0.0, 0.0, 4.0"));
    TEST_P14_ASSERT(app.obra().estructura().cargas_nudos.empty());

    // 7.2 Cargas en Barras: Carga_barra_nueva_carga, Carga_barra_editar_carga, Editar_hipotesis_cargas_barras,
    //     Carga_barra_activar_desactiva_pp y Carga_barra_borrar_carga
    TEST_P14_ASSERT(app.execute_command("Carga_barra_nueva_carga"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("3.0, 0.0, 4.0")); // Viga dintel
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::CargaBarra);
    app.dlg_carga_barra().set_hipotesis_id(hip_q_id);
    app.dlg_carga_barra().set_tipo(model::TipoCargaBarra::Trapezoidal);
    app.dlg_carga_barra().set_q_ini_kn_m(12.0);
    app.dlg_carga_barra().set_q_fin_kn_m(24.0);
    app.dlg_carga_barra().set_x_ini_rel(0.10);
    app.dlg_carga_barra().set_x_fin_rel(0.90);
    app.dlg_carga_barra().set_sistema_ejes(model::SistemaEjesCarga::ProyeccionHorizontal);
    app.dlg_carga_barra().set_direccion({0.0, 0.0, -1.0});
    app.dlg_carga_barra().set_delta_temp_uniforme_c(25.0);
    app.dlg_carga_barra().set_delta_temp_gradiente_c(10.0);
    app.dlg_carga_barra().set_axil_pretensado_kn(150.0);
    app.dlg_carga_barra().set_excentricidad_pretensado_m(0.08);
    TEST_P14_ASSERT(app.confirm_carga_barra_dialog());
    TEST_P14_ASSERT(app.obra().estructura().cargas_lineales.size() == 1);
    TEST_P14_ASSERT(app.obra().estructura().cargas_lineales.front().tipo == model::TipoCargaBarra::Trapezoidal);
    TEST_P14_ASSERT(std::abs(app.obra().estructura().cargas_lineales.front().q_fin_kn_m - 24.0) < 1e-6);
    TEST_P14_ASSERT(std::abs(app.obra().estructura().cargas_lineales.front().axil_pretensado_kn - 150.0) < 1e-6);

    // Editar carga en barra (Carga_barra_editar_carga) y cambiar hipótesis (Editar_hipotesis_cargas_barras)
    TEST_P14_ASSERT(app.execute_command("Carga_barra_editar_carga"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("3.0, 0.0, 4.0"));
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::CargaBarra);
    app.dlg_carga_barra().set_tipo(model::TipoCargaBarra::Puntual);
    app.dlg_carga_barra().set_q_ini_kn_m(40.0);
    app.dlg_carga_barra().set_x_ini_rel(0.50);
    TEST_P14_ASSERT(app.confirm_carga_barra_dialog());
    TEST_P14_ASSERT(app.obra().estructura().cargas_lineales.size() == 1);
    TEST_P14_ASSERT(app.obra().estructura().cargas_lineales.front().tipo == model::TipoCargaBarra::Puntual);
    TEST_P14_ASSERT(std::abs(app.obra().estructura().cargas_lineales.front().q_ini_kn_m - 40.0) < 1e-6);

    TEST_P14_ASSERT(app.execute_command("Editar_hipotesis_cargas_barras"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("3.0, 0.0, 4.0"));
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::CargaBarra);
    app.dlg_carga_barra().set_hipotesis_id(hip_t_id);
    TEST_P14_ASSERT(app.confirm_carga_barra_dialog());
    TEST_P14_ASSERT(app.obra().estructura().cargas_lineales.front().hipotesis_id == hip_t_id);

    // Conmutar peso propio de la barra (Carga_barra_activar_desactiva_pp) y borrar carga (Carga_barra_borrar_carga)
    TEST_P14_ASSERT(app.obra().find_barra(viga_id)->incluir_peso_propio);
    TEST_P14_ASSERT(app.execute_command("Carga_barra_activar_desactiva_pp"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("3.0, 0.0, 4.0"));
    TEST_P14_ASSERT(!app.obra().find_barra(viga_id)->incluir_peso_propio);

    TEST_P14_ASSERT(app.execute_command("Carga_barra_borrar_carga"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("3.0, 0.0, 4.0"));
    TEST_P14_ASSERT(app.obra().estructura().cargas_lineales.empty());

    // 7.3 Cargas Superficiales en Paños: crear paño + segunda viga portante para verificar reparto automático a barras
    TEST_P14_ASSERT(app.execute_command("Barra_Nueva"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("0.0, 5.0, 4.0"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("6.0, 5.0, 4.0"));
    TEST_P14_ASSERT(app.handle_viewport_right_click());

    TEST_P14_ASSERT(app.execute_command("Panyo_Nuevo"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("0.0, 0.0, 4.0"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("6.0, 0.0, 4.0"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("6.0, 5.0, 4.0"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("0.0, 5.0, 4.0"));
    TEST_P14_ASSERT(app.handle_viewport_right_click());
    TEST_P14_ASSERT(app.obra().estructura().panyos.size() == 1);
    const std::uint32_t panyo_id = app.obra().estructura().panyos.front().id;
    app.obra_mut().set_direccion_reparto_panyo(panyo_id, {0.0, 1.0, 0.0});

    // Introducir carga superficial en paño (nueva_superficie_carga) -> recalcula reparto a barras portantes
    TEST_P14_ASSERT(app.execute_command("nueva_superficie_carga"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("3.0, 2.5, 4.0"));
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::CargaSuperficialPanyo);
    app.dlg_carga_superficial_panyo().set_hipotesis_id(hip_q_id);
    app.dlg_carga_superficial_panyo().set_valor_kn_m2(3.50);
    app.dlg_carga_superficial_panyo().set_ambito(model::AmbitoCargaSuperficial::SubPoligonoInterior);
    app.dlg_carga_superficial_panyo().set_es_variable(true);
    app.dlg_carga_superficial_panyo().set_valor_q2_kn_m2(4.00);
    app.dlg_carga_superficial_panyo().set_valor_q3_kn_m2(4.50);
    TEST_P14_ASSERT(app.confirm_carga_superficial_panyo_dialog());
    TEST_P14_ASSERT(app.obra().estructura().cargas_superficiales.size() == 1);
    TEST_P14_ASSERT(!app.obra().estructura().cargas_lineales.empty()); // Cargas lineales repartidas a las barras del paño

    // Editar carga superficial (editar_superficie_carga) y cambiar hipótesis (Editar_hipotesis_superficie_carga)
    TEST_P14_ASSERT(app.execute_command("editar_superficie_carga"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("3.0, 2.5, 4.0"));
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::CargaSuperficialPanyo);
    app.dlg_carga_superficial_panyo().set_valor_kn_m2(5.00);
    app.dlg_carga_superficial_panyo().set_ambito(model::AmbitoCargaSuperficial::BandaRectangular);
    TEST_P14_ASSERT(app.confirm_carga_superficial_panyo_dialog());
    TEST_P14_ASSERT(std::abs(app.obra().estructura().cargas_superficiales.front().valor_kn_m2 - 5.00) < 1e-6);

    TEST_P14_ASSERT(app.execute_command("Editar_hipotesis_superficie_carga"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("3.0, 2.5, 4.0"));
    app.dlg_carga_superficial_panyo().set_hipotesis_id(hip_v_id);
    TEST_P14_ASSERT(app.confirm_carga_superficial_panyo_dialog());
    TEST_P14_ASSERT(app.obra().estructura().cargas_superficiales.front().hipotesis_id == hip_v_id);

    // Borrar carga superficial del paño (borrar_superficie_carga) -> limpia también las cargas repartidas
    TEST_P14_ASSERT(app.execute_command("borrar_superficie_carga"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("3.0, 2.5, 4.0"));
    TEST_P14_ASSERT(app.obra().estructura().cargas_superficiales.empty());
    TEST_P14_ASSERT(app.obra().estructura().cargas_lineales.empty());

    // 7.4 Cargas en Láminas: nueva_carga_lamina, editar_carga_lamina, editar_hipotesis_cargas_laminas,
    //     activar_desactiva_pp_lamina y borrar_cargas_laminas
    TEST_P14_ASSERT(app.execute_command("Lamina_Nueva"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("0.0, 0.0, 0.0"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("6.0, 0.0, 0.0"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("6.0, 5.0, 0.0"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("0.0, 5.0, 0.0"));
    TEST_P14_ASSERT(app.handle_viewport_right_click());
    TEST_P14_ASSERT(app.obra().estructura().laminas.size() == 1);
    const std::uint32_t lamina_id = app.obra().estructura().laminas.front().id;

    TEST_P14_ASSERT(app.execute_command("nueva_carga_lamina"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("3.0, 2.5, 0.0"));
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::CargaLamina);
    app.dlg_carga_lamina().set_hipotesis_id(hip_q_id);
    app.dlg_carga_lamina().set_tipo(model::TipoCargaLamina::SuperficialSubPoligono);
    app.dlg_carga_lamina().set_valor_kn_m2_o_kn(6.25);
    app.dlg_carga_lamina().set_sistema_ejes(model::SistemaEjesCarga::Locales);
    app.dlg_carga_lamina().set_delta_temp_uniforme_c(18.0);
    app.dlg_carga_lamina().set_delta_temp_gradiente_c(8.0);
    TEST_P14_ASSERT(app.confirm_carga_lamina_dialog());
    TEST_P14_ASSERT(app.obra().estructura().cargas_laminas.size() == 1);
    TEST_P14_ASSERT(std::abs(app.obra().estructura().cargas_laminas.front().valor_kn_m2_o_kn - 6.25) < 1e-6);

    TEST_P14_ASSERT(app.execute_command("editar_carga_lamina"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("3.0, 2.5, 0.0"));
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::CargaLamina);
    app.dlg_carga_lamina().set_tipo(model::TipoCargaLamina::TermicaUniformeYGradiente);
    app.dlg_carga_lamina().set_delta_temp_uniforme_c(32.0);
    TEST_P14_ASSERT(app.confirm_carga_lamina_dialog());
    TEST_P14_ASSERT(app.obra().estructura().cargas_laminas.size() == 1);
    TEST_P14_ASSERT(std::abs(app.obra().estructura().cargas_laminas.front().delta_temp_uniforme_c - 32.0) < 1e-6);

    TEST_P14_ASSERT(app.execute_command("editar_hipotesis_cargas_laminas"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("3.0, 2.5, 0.0"));
    app.dlg_carga_lamina().set_hipotesis_id(hip_t_id);
    TEST_P14_ASSERT(app.confirm_carga_lamina_dialog());
    TEST_P14_ASSERT(app.obra().estructura().cargas_laminas.front().hipotesis_id == hip_t_id);

    TEST_P14_ASSERT(app.obra().find_lamina(lamina_id)->incluir_peso_propio);
    TEST_P14_ASSERT(app.execute_command("activar_desactiva_pp_lamina"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("3.0, 2.5, 0.0"));
    TEST_P14_ASSERT(!app.obra().find_lamina(lamina_id)->incluir_peso_propio);

    TEST_P14_ASSERT(app.execute_command("borrar_cargas_laminas"));
    TEST_P14_ASSERT(app.apply_exact_coordinate_expression("3.0, 2.5, 0.0"));
    TEST_P14_ASSERT(app.obra().estructura().cargas_laminas.empty());

    // 8. Fase 14 (A-038 / P-15.4 / T-023): Diálogo Modal Interactivo del Generador de Pórticos (ed3genport)
    //    y Asistentes de Importación DXF/TXT e IFC
    // 8.1 Flujo AsistenteNuevaObra -> ModoCreacionNuevaObra::GeneradorPorticos -> ActiveModalDialog::GeneradorPorticos
    TEST_P14_ASSERT(app.execute_command("Archivo_Nuevo"));
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::NuevaObraClave);
    app.dlg_nueva_obra().set_nombre_fichero("NaveGenPortA038.ed3");
    app.dlg_nueva_obra().set_descripcion("Nave industrial multi-vano con correas, nieve y viento CTE");
    TEST_P14_ASSERT(app.confirm_dialogo_nueva_obra());
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::AsistenteNuevaObra);

    app.wizard_nueva_obra().set_modo_seleccionado(gui::ModoCreacionNuevaObra::GeneradorPorticos);
    TEST_P14_ASSERT(app.confirm_asistente_nueva_obra());
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::GeneradorPorticos);

    // Configurar todos los parámetros de DialogoGeneradorPorticos (codes::ConfiguracionGeneradorPorticos):
    auto& dlg_gp = app.dlg_generador_porticos();
    // a) Geometría de Pórticos y Vanos Adosados + Cerramientos
    dlg_gp.set_numero_porticos(5);
    dlg_gp.set_separacion_porticos_m(6.50);
    TEST_P14_ASSERT(dlg_gp.numero_porticos() == 5);
    TEST_P14_ASSERT(std::abs(dlg_gp.separacion_porticos_m() - 6.50) < 1e-6);

    dlg_gp.set_vano_activo_index(0);
    dlg_gp.set_tipologia_vano_activo(codes::TipoPorticoNave::DosAguas);
    dlg_gp.set_luz_vano_activo_m(18.0);
    dlg_gp.set_altura_pilar_izq_vano_activo_m(6.50);
    dlg_gp.set_altura_pilar_der_vano_activo_m(6.50);
    dlg_gp.set_altura_cumbrera_vano_activo_m(8.80);

    // Añadir un segundo vano adosado a un agua y un tercer vano en celosía (y eliminar el tercero para probar add/remove)
    dlg_gp.add_vano_adosado();
    TEST_P14_ASSERT(dlg_gp.vano_activo_index() == 1 && dlg_gp.num_vanos() == 2);
    dlg_gp.set_tipologia_vano_activo(codes::TipoPorticoNave::UnAgua);
    dlg_gp.set_luz_vano_activo_m(12.0);
    dlg_gp.set_altura_pilar_izq_vano_activo_m(6.50);
    dlg_gp.set_altura_pilar_der_vano_activo_m(5.00);

    dlg_gp.add_vano_adosado();
    TEST_P14_ASSERT(dlg_gp.vano_activo_index() == 2 && dlg_gp.num_vanos() == 3);
    dlg_gp.set_tipologia_vano_activo(codes::TipoPorticoNave::Celosia);
    TEST_P14_ASSERT(dlg_gp.remove_vano_activo());
    TEST_P14_ASSERT(dlg_gp.num_vanos() == 2);

    dlg_gp.set_cerramiento_cubierta(true);
    dlg_gp.set_cerramiento_lateral(true);
    dlg_gp.set_peso_cerramiento_cubierta_kn_m2(0.30);
    dlg_gp.set_peso_cerramiento_fachada_kn_m2(0.35);
    dlg_gp.set_sobrecarga_uso_cubierta_kn_m2(0.45);

    // b) Correas de Cubierta y Fachada + Predimensionamiento en vivo
    dlg_gp.set_serie_correas("CF");
    dlg_gp.set_acero_correas("S355");
    dlg_gp.set_separacion_correas_m(1.40);
    dlg_gp.set_fijacion_correas(codes::TipoFijacionCorrea::Gancho);
    dlg_gp.set_num_vanos_continuos_correa(3);
    const auto& res_cor = dlg_gp.dimensionar_correas_en_vivo();
    TEST_P14_ASSERT(!res_cor.perfil_optimo.empty());
    TEST_P14_ASSERT(res_cor.perfil_optimo.find("CF-") != std::string::npos);
    TEST_P14_ASSERT(res_cor.aprovechamiento_tension_pct > 0.0);
    TEST_P14_ASSERT(res_cor.aprovechamiento_flecha_pct > 0.0);
    TEST_P14_ASSERT(res_cor.num_correas_por_faldon >= 4);

    // Probar también serie IPE y fijación CubiertaRigida
    dlg_gp.set_serie_correas("IPE");
    dlg_gp.set_fijacion_correas(codes::TipoFijacionCorrea::CubiertaRigida);
    TEST_P14_ASSERT(dlg_gp.dimensionar_correas_en_vivo().perfil_optimo.find("IPE") != std::string::npos);
    dlg_gp.set_serie_correas("ZF");

    // c) Sobrecarga de Nieve y Acción de Viento + Previsualización alámbrica 3D dinámica
    dlg_gp.set_zona_nieve(3);
    dlg_gp.set_altitud_nieve_m(650.0);
    dlg_gp.set_coef_exposicion_nieve_ce(1.15);
    dlg_gp.set_zona_viento(codes::ZonaEolicaCte::ZonaC_29ms);
    dlg_gp.set_grado_aspereza_viento(codes::GradoAsperezaEntorno::GradoII_RuralLlano);
    dlg_gp.set_con_huecos_presion_interior(true);
    TEST_P14_ASSERT(std::abs(dlg_gp.coef_exposicion_nieve_ce() - 1.15) < 1e-6);
    TEST_P14_ASSERT(dlg_gp.con_huecos_presion_interior());
    TEST_P14_ASSERT(dlg_gp.preview_wireframe_3d().size() >= 30);

    // Confirmar DialogoGeneradorPorticos -> exporta a Obra y pasa automáticamente a DatosGenerales en modo asistente inicial
    TEST_P14_ASSERT(app.confirm_generador_porticos_dialog());
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::DatosGenerales);
    TEST_P14_ASSERT(app.dlg_datos_generales().modo_asistente_inicial());
    TEST_P14_ASSERT(app.obra().estructura().nudos.size() >= 35); // 5 pórticos x 2 vanos (7 nudos por pórtico)
    TEST_P14_ASSERT(app.obra().estructura().barras.size() >= 25);
    TEST_P14_ASSERT(!app.obra().estructura().panyos.empty());
    TEST_P14_ASSERT(!app.obra().estructura().cargas_superficiales.empty());
    TEST_P14_ASSERT(app.obra().estructura().hipotesis.size() >= 11); // PP, G1, N1, V1..V8
    TEST_P14_ASSERT(app.confirm_dialogo_datos_generales());
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::None);

    // 8.2 Asistentes de Importación DXF/TXT e IFC desde fichero real en disco y con fallback limpio
    const std::string tmp_dxf_path = "test_import_a038_temp.dxf";
    const std::string tmp_txt_path = "test_import_a038_temp.txt";
    const std::string tmp_ifc_path = "test_import_a038_temp.ifc";

    {
        std::ofstream dxf_out(tmp_dxf_path);
        dxf_out << "0\nSECTION\n2\nENTITIES\n"
                << "0\nLINE\n8\nPILARES\n10\n0.0\n20\n0.0\n30\n0.0\n11\n0.0\n21\n0.0\n31\n5.0\n"
                << "0\nLINE\n8\nPILARES\n10\n8.0\n20\n0.0\n30\n0.0\n11\n8.0\n21\n0.0\n31\n5.0\n"
                << "0\nLINE\n8\nVIGAS\n10\n0.0\n20\n0.0\n30\n5.0\n11\n8.0\n21\n0.0\n31\n5.0\n"
                << "0\nENDSEC\n0\nEOF\n";
    }
    {
        std::ofstream txt_out(tmp_txt_path);
        txt_out << "# Nudos y barras en formato X1 Y1 Z1 X2 Y2 Z2\n"
                << "0.0 0.0 0.0 0.0 0.0 4.5\n"
                << "6.0 0.0 0.0 6.0 0.0 4.5\n"
                << "0.0 0.0 4.5 6.0 0.0 4.5\n"
                << "0.0 4.0 0.0 0.0 4.0 4.5\n";
    }
    {
        std::ofstream ifc_out(tmp_ifc_path);
        ifc_out << "ISO-10303-21;\nHEADER;\nENDSEC;\nDATA;\n"
                << "#10=IFCCARTESIANPOINT((0.,0.,0.));\n"
                << "#11=IFCCARTESIANPOINT((0.,0.,4.0));\n"
                << "#12=IFCCARTESIANPOINT((7.5,0.,0.));\n"
                << "#13=IFCCARTESIANPOINT((7.5,0.,4.0));\n"
                << "#20=IFCCOLUMN('C1',#10,#11);\n"
                << "#21=IFCCOLUMN('C2',#12,#13);\n"
                << "#22=IFCBEAM('B1',#11,#13);\n"
                << "ENDSEC;\nEND-ISO-10303-21;\n";
    }

    // a) Importación DXF desde fichero en disco vía AsistenteNuevaObra
    TEST_P14_ASSERT(app.execute_command("Archivo_Nuevo"));
    app.dlg_nueva_obra().set_nombre_fichero("ObraImportDXF");
    TEST_P14_ASSERT(app.confirm_dialogo_nueva_obra());
    app.wizard_nueva_obra().set_modo_seleccionado(gui::ModoCreacionNuevaObra::ImportacionDxfDwgTxt);
    app.wizard_nueva_obra().set_ruta_fichero_importacion(tmp_dxf_path);
    app.wizard_nueva_obra().set_perfil_importacion_defecto("IPE 270");
    app.wizard_nueva_obra().set_material_importacion_defecto("S355");
    TEST_P14_ASSERT(app.confirm_asistente_nueva_obra());
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::DatosGenerales);
    TEST_P14_ASSERT(app.obra().estructura().nudos.size() == 4);
    TEST_P14_ASSERT(app.obra().estructura().barras.size() == 3);
    TEST_P14_ASSERT(app.obra().estructura().barras.front().perfil == "IPE 270");
    TEST_P14_ASSERT(app.confirm_dialogo_datos_generales());

    // b) Importación TXT desde ActiveModalDialog::ImportacionDxfIfc (Obra_ImportarDxfTxt)
    TEST_P14_ASSERT(app.execute_command("Obra_ImportarDxfTxt"));
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::ImportacionDxfIfc);
    app.wizard_nueva_obra().set_ruta_fichero_importacion(tmp_txt_path);
    TEST_P14_ASSERT(app.confirm_importacion_dxf_ifc_dialog());
    TEST_P14_ASSERT(app.obra().estructura().barras.size() == 4);

    // c) Importación IFC desde fichero en disco vía AsistenteNuevaObra
    TEST_P14_ASSERT(app.execute_command("Archivo_Nuevo"));
    app.dlg_nueva_obra().set_nombre_fichero("ObraImportIFC");
    TEST_P14_ASSERT(app.confirm_dialogo_nueva_obra());
    app.wizard_nueva_obra().set_modo_seleccionado(gui::ModoCreacionNuevaObra::IntroduccionAutomaticaIFC);
    app.wizard_nueva_obra().set_ruta_fichero_importacion(tmp_ifc_path);
    TEST_P14_ASSERT(app.confirm_asistente_nueva_obra());
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::DatosGenerales);
    TEST_P14_ASSERT(app.obra().estructura().nudos.size() == 4);
    TEST_P14_ASSERT(app.obra().estructura().barras.size() == 3);
    TEST_P14_ASSERT(app.confirm_dialogo_datos_generales());

    std::remove(tmp_dxf_path.c_str());
    std::remove(tmp_txt_path.c_str());
    std::remove(tmp_ifc_path.c_str());

    // -------------------------------------------------------------------------
    // 9. FASE 14 (A-039 / P-15.5 / T-024): Diálogos Modales Interactivos de
    //    Consulta de Resultados 3D, Edición Modal de Zapatas/Placas de Anclaje
    //    y Exportación a Disco (`GetSaveFileNameW`)
    // -------------------------------------------------------------------------
    app.load_default_demo_project();
    TEST_P14_ASSERT(app.obra().abierta());
    TEST_P14_ASSERT(!app.obra().estructura().barras.empty());
    TEST_P14_ASSERT(!app.obra().estructura().laminas.empty());

    // 9.1 Diálogo Modal Interactivo de Consulta de Resultados 3D (ActiveModalDialog::ConsultaResultados3d)
    TEST_P14_ASSERT(app.execute_command("Calculo_esfuerzos3D"));
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::ConsultaResultados3d);

    auto& dlg_res3d = app.dlg_consulta_resultados_3d();
    dlg_res3d.seleccionar_combinacion_tipo(app.obra(), app.last_solver_summary(), "ELU");
    TEST_P14_ASSERT(dlg_res3d.origen_caso() == cad::ModoOrigenDeformada::Combinacion);
    dlg_res3d.set_componente_esfuerzo_barra(cad::ComponenteEsfuerzoBarra::Axil_N);
    dlg_res3d.set_usar_envolvente_barras(true);
    dlg_res3d.set_magnitud_isovalor_lamina(cad::MagnitudIsovalorLamina::Cuantia_WoodArmer_InfX);
    dlg_res3d.set_factor_escala_deformada(125.0);
    dlg_res3d.set_mostrar_reacciones_apoyos(true);
    dlg_res3d.set_colorear_por_aprovechamiento(true);
    TEST_P14_ASSERT(app.confirm_consulta_resultados_3d_dialog());
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::None);
    TEST_P14_ASSERT(!app.last_deformed_scene().barras_deformadas.empty());
    TEST_P14_ASSERT(std::abs(app.last_deformed_scene().factor_escala_desplazamientos - 125.0) < 1e-6);
    TEST_P14_ASSERT(!app.last_bar_diagrams().empty());
    TEST_P14_ASSERT(app.last_bar_diagrams().front().componente == cad::ComponenteEsfuerzoBarra::Axil_N);
    TEST_P14_ASSERT(app.last_bar_diagrams().front().es_envolvente);
    TEST_P14_ASSERT(!app.last_shell_isovalues().triangulos.empty());
    TEST_P14_ASSERT(app.last_shell_isovalues().magnitud == cad::MagnitudIsovalorLamina::Cuantia_WoodArmer_InfX);
    TEST_P14_ASSERT(!app.last_support_reactions().empty());
    TEST_P14_ASSERT(!app.last_utilization_colors().empty());

    // Verificar cambio a ELS y Sismo
    TEST_P14_ASSERT(app.open_consulta_resultados_3d_dialog());
    dlg_res3d.seleccionar_combinacion_tipo(app.obra(), app.last_solver_summary(), "ELS");
    dlg_res3d.set_componente_esfuerzo_barra(cad::ComponenteEsfuerzoBarra::Cortante_Tz);
    TEST_P14_ASSERT(app.confirm_consulta_resultados_3d_dialog());
    TEST_P14_ASSERT(app.last_bar_diagrams().front().componente == cad::ComponenteEsfuerzoBarra::Cortante_Tz);

    TEST_P14_ASSERT(app.open_consulta_resultados_3d_dialog());
    dlg_res3d.seleccionar_combinacion_tipo(app.obra(), app.last_solver_summary(), "Sismo");
    dlg_res3d.set_componente_esfuerzo_barra(cad::ComponenteEsfuerzoBarra::Torsor_Mt);
    dlg_res3d.set_magnitud_isovalor_lamina(cad::MagnitudIsovalorLamina::Tension_VonMises_Max);
    TEST_P14_ASSERT(app.confirm_consulta_resultados_3d_dialog());
    TEST_P14_ASSERT(app.last_bar_diagrams().front().componente == cad::ComponenteEsfuerzoBarra::Torsor_Mt);
    TEST_P14_ASSERT(app.last_shell_isovalues().magnitud == cad::MagnitudIsovalorLamina::Tension_VonMises_Max);

    // 9.2 Diálogo Modal Interactivo de Edición de Zapatas, Encepados y Vigas (ActiveModalDialog::EdicionElementoCimentacion)
    app.switch_solapa(model::SolapaActiva::Cimentacion);
    TEST_P14_ASSERT(app.execute_command("editar_zapata"));
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::EdicionElementoCimentacion);
    auto& dlg_cim = app.dlg_edicion_cimentacion();
    TEST_P14_ASSERT(dlg_cim.modo() == gui::ModoElementoCimentacionModal::Zapata);
    TEST_P14_ASSERT(dlg_cim.dimensionar_en_vivo(app.obra(), app.last_solver_summary()));
    dlg_cim.set_dimensiones_zapata_m(2.60, 2.60, 0.75);
    dlg_cim.set_armado_zapata(14, 16.0, 14, 16.0);
    dlg_cim.set_tension_admisible_terreno_kpa(250.0);
    dlg_cim.comprobar_en_vivo(app.obra(), app.last_solver_summary());
    TEST_P14_ASSERT(dlg_cim.aprovechamiento_actual() > 0.0);
    TEST_P14_ASSERT(!dlg_cim.diagnostico_en_vivo().empty());
    TEST_P14_ASSERT(app.confirm_edicion_cimentacion_dialog());
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::None);
    TEST_P14_ASSERT(!app.last_foundation_model().zapatas.empty());
    TEST_P14_ASSERT(std::abs(app.last_foundation_model().zapatas.front().ancho_x_m - 2.60) < 1e-6);
    TEST_P14_ASSERT(std::abs(app.last_foundation_model().zapatas.front().canto_total_m - 0.75) < 1e-6);

    // Encepado y Viga de atado en vivo
    TEST_P14_ASSERT(app.execute_command("editar_encepado"));
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::EdicionElementoCimentacion);
    TEST_P14_ASSERT(dlg_cim.modo() == gui::ModoElementoCimentacionModal::Encepado);
    dlg_cim.set_dimensiones_encepado_m(2.40, 1.10, 0.90);
    dlg_cim.set_armado_tirante_encepado(8, 20.0);
    dlg_cim.dimensionar_en_vivo(app.obra(), app.last_solver_summary());
    TEST_P14_ASSERT(app.confirm_edicion_cimentacion_dialog());
    TEST_P14_ASSERT(!app.last_foundation_model().encepados.empty());

    TEST_P14_ASSERT(app.execute_command("editar_viga_atado"));
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::EdicionElementoCimentacion);
    TEST_P14_ASSERT(dlg_cim.modo() == gui::ModoElementoCimentacionModal::VigaCimentacion);
    dlg_cim.set_dimensiones_viga_m(0.45, 0.55);
    dlg_cim.set_armado_viga(4, 16.0, 4, 16.0, 8.0, 0.15);
    dlg_cim.comprobar_en_vivo(app.obra(), app.last_solver_summary());
    TEST_P14_ASSERT(app.confirm_edicion_cimentacion_dialog());
    app.switch_solapa(model::SolapaActiva::Estructura);

    // 9.3 Diálogo Modal Interactivo de Edición de Placas de Anclaje (ActiveModalDialog::EdicionPlacaAnclaje)
    TEST_P14_ASSERT(app.execute_command("Placas_Anclaje_editar"));
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::EdicionPlacaAnclaje);
    auto& dlg_pa = app.dlg_edicion_placa_anclaje();
    dlg_pa.set_dimensiones_placa_mm(480.0, 480.0, 28.0);
    dlg_pa.set_acero_placa("S355", 355.0, 510.0);
    dlg_pa.set_pernos(8, 24.0, 450.0);
    dlg_pa.set_con_rigidizadores(true, 12.0, 140.0);
    dlg_pa.set_gargantas_soldadura_mm(10.0, 8.0);
    dlg_pa.comprobar_en_vivo(app.obra(), app.last_solver_summary());
    TEST_P14_ASSERT(!dlg_pa.diagnostico_en_vivo().empty());
    TEST_P14_ASSERT(app.confirm_edicion_placa_anclaje_dialog());
    TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::None);
    TEST_P14_ASSERT(!app.last_baseplates().empty());
    TEST_P14_ASSERT(std::abs(app.last_baseplates().front().ancho_lx_mm - 480.0) < 1e-6);
    TEST_P14_ASSERT(std::abs(app.last_baseplates().front().espesor_e_mm - 28.0) < 1e-6);
    TEST_P14_ASSERT(app.last_baseplates().front().pernos.size() == 8);
    TEST_P14_ASSERT(!app.last_baseplates().front().rigidizadores.empty());

    // 9.4 Diálogo Modal de Exportación a Disco Real (ActiveModalDialog::ExportacionFichero)
    //     Verifica escritura física en disco para los 15 formatos de Listados, Planos y Modelos BIM/Fabricación
    struct ExportTestSpec {
        gui::FormatoExportacionUnificado fmt;
        const char* filename;
    };
    const ExportTestSpec export_specs[] = {
        {gui::FormatoExportacionUnificado::Listado_PDF,    "test_a039_export_listado.pdf"},
        {gui::FormatoExportacionUnificado::Listado_DOCX,   "test_a039_export_listado.docx"},
        {gui::FormatoExportacionUnificado::Listado_RTF,    "test_a039_export_listado.rtf"},
        {gui::FormatoExportacionUnificado::Listado_HTML,   "test_a039_export_listado.html"},
        {gui::FormatoExportacionUnificado::Listado_TXT,    "test_a039_export_listado.txt"},
        {gui::FormatoExportacionUnificado::Listado_CSV,    "test_a039_export_listado.csv"},
        {gui::FormatoExportacionUnificado::Plano_DXF,      "test_a039_export_plano.dxf"},
        {gui::FormatoExportacionUnificado::Plano_SVG_DWG,  "test_a039_export_plano.svg"},
        {gui::FormatoExportacionUnificado::Plano_PDF,      "test_a039_export_plano.pdf"},
        {gui::FormatoExportacionUnificado::BIM_IFC2x3,     "test_a039_export_ifc2x3.ifc"},
        {gui::FormatoExportacionUnificado::BIM_IFC4,       "test_a039_export_ifc4.ifc"},
        {gui::FormatoExportacionUnificado::BIM_GLTF2,      "test_a039_export_scene.gltf"},
        {gui::FormatoExportacionUnificado::BIM_CIS2,       "test_a039_export_cis2.stp"},
        {gui::FormatoExportacionUnificado::BIM_Tekla,      "test_a039_export_tekla.txt"},
        {gui::FormatoExportacionUnificado::BIM_TecnoMETAL, "test_a039_export_tecnometal.txt"}
    };

    for (const auto& sp : export_specs) {
        TEST_P14_ASSERT(app.execute_command("Archivo_ExportarFichero"));
        TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::ExportacionFichero);
        app.dlg_exportacion_fichero().set_formato(sp.fmt);
        app.dlg_exportacion_fichero().set_ruta_fichero_salida(sp.filename);
        TEST_P14_ASSERT(app.confirm_exportacion_fichero_dialog());
        TEST_P14_ASSERT(app.active_modal_dialog() == gui::ActiveModalDialog::None);
        TEST_P14_ASSERT(app.dlg_exportacion_fichero().ultimos_bytes_escritos() > 64);

        std::ifstream ifs(sp.filename, std::ios::binary | std::ios::ate);
        TEST_P14_ASSERT(ifs.is_open());
        TEST_P14_ASSERT(static_cast<std::size_t>(ifs.tellg()) ==
                        app.dlg_exportacion_fichero().ultimos_bytes_escritos());
        ifs.close();
        std::remove(sp.filename);
    }
}
