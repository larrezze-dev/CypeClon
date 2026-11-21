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
}
