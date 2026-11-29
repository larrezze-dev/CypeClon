#include "gui/app_window.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>

namespace {

void check_p16(bool cond, const char* expr, const char* file, int line) {
    if (!cond) {
        std::cerr << "[FAIL Phase 16] " << file << ":" << line << " -> " << expr << "\n";
        std::exit(1);
    }
}

#define TEST_P16_ASSERT(expr) check_p16((expr), #expr, __FILE__, __LINE__)

} // namespace

void run_phase16_ribbon_cad_pushover_tests() {
    using namespace cypeclon;
    using namespace cypeclon::gui;

    AppWindow app;
    app.load_default_demo_project();

    // =========================================================================
    // 1. A-042: Submenús Desplegables del Ribbon (`SubmenuDesplegable` / `SubmenuModeless`)
    //    y Sistema Transaccional `Undo/Redo` (`Ctrl+Z` / `Ctrl+Y`) con Instantáneas Binarias
    // =========================================================================
    TEST_P16_ASSERT(!app.open_ribbon_submenu().visible);
    TEST_P16_ASSERT(app.execute_command("dimensionar"));
    TEST_P16_ASSERT(app.open_ribbon_submenu().visible);
    TEST_P16_ASSERT(app.open_ribbon_submenu().parent_command_id == "dimensionar");
    TEST_P16_ASSERT(app.open_ribbon_submenu().items.size() == 6); // 6 subcomandos completos sin truncar al 3.º

    // Ejecutar el 4.º subcomando ("pv_calc" — Dimensionar Vigas) desde el popup del submenú
    TEST_P16_ASSERT(app.execute_ribbon_submenu_item(3));
    TEST_P16_ASSERT(!app.open_ribbon_submenu().visible);
    TEST_P16_ASSERT(!app.obra().estructura().porticos_vigas.empty());

    // Probar también `pilares_calc` (3.er subcomando de `dimensionar`)
    TEST_P16_ASSERT(app.execute_command("pilares_calc"));
    TEST_P16_ASSERT(!app.obra().estructura().pilares.empty());

    // Probar Undo / Redo de instantánea de obra (`Edicion_Deshacer` / `Edicion_Rehacer`)
    const std::size_t nudos_before = app.obra().estructura().nudos.size();
    const std::size_t barras_before = app.obra().estructura().barras.size();

    // Crear un pilar H.A. nuevo usando `pilares_nuevo_top` (guarda snapshot de Undo automáticamente)
    TEST_P16_ASSERT(app.execute_command("pilares_nuevo_top"));
    TEST_P16_ASSERT(app.active_receptor_id() == "pilares_nuevo_top");
    TEST_P16_ASSERT(app.apply_exact_coordinate_input({25.0, 10.0, 0.0}, false));
    TEST_P16_ASSERT(app.obra().estructura().barras.size() == barras_before + 1);
    TEST_P16_ASSERT(app.can_undo_action());

    // Deshacer (Ctrl+Z) -> vuelve al número original de barras y nudos
    TEST_P16_ASSERT(app.execute_command("Edicion_Deshacer"));
    TEST_P16_ASSERT(app.obra().estructura().barras.size() == barras_before);
    TEST_P16_ASSERT(app.obra().estructura().nudos.size() == nudos_before);
    TEST_P16_ASSERT(app.can_redo_action());

    // Rehacer (Ctrl+Y) -> restaura el pilar H.A. creado
    TEST_P16_ASSERT(app.execute_command("Edicion_Rehacer"));
    TEST_P16_ASSERT(app.obra().estructura().barras.size() == barras_before + 1);

    // =========================================================================
    // 2. A-043: Herramientas CAD de Transformación 3D (`copia_multiple`, `movimiento_multiple`,
    //    `giro_multiple_plano_xy`, `simetria_multiple_plano_xy`), Acotación 3D (`Planos_Cotas_Anadir`)
    //    y Diálogo Modal de Rejilla 3D (`Planos_Rejilla`)
    // =========================================================================
    TEST_P16_ASSERT(app.execute_command("Planos_Rejilla"));
    TEST_P16_ASSERT(app.active_modal_dialog() == ActiveModalDialog::RejillaTrabajo);
    app.dlg_rejilla_trabajo().set_pasos_m(6.0, 8.0);
    app.dlg_rejilla_trabajo().set_num_lineas(6, 4);
    TEST_P16_ASSERT(app.confirm_rejilla_trabajo_dialog());
    TEST_P16_ASSERT(app.active_modal_dialog() == ActiveModalDialog::None);
    TEST_P16_ASSERT(!app.obra().estructura().rejillas.empty());
    TEST_P16_ASSERT(app.obra().estructura().rejillas.front().coordenadas_x.size() == 6);
    TEST_P16_ASSERT(app.obra().estructura().rejillas.front().coordenadas_y.size() == 4);

    // Añadir cota lineal 3D interactiva (`Planos_Cotas_Anadir`) con 2 puntos
    const std::size_t dims_before = app.dimensions().dimensions().size();
    TEST_P16_ASSERT(app.execute_command("Planos_Cotas_Anadir"));
    TEST_P16_ASSERT(app.apply_exact_coordinate_input({0.0, 0.0, 0.0}, false));
    TEST_P16_ASSERT(app.apply_exact_coordinate_input({16.0, 0.0, 0.0}, false));
    TEST_P16_ASSERT(app.dimensions().dimensions().size() == dims_before + 1);
    TEST_P16_ASSERT(std::abs(app.dimensions().dimensions().back().measured_length_m - 16.0) < 1e-6);

    // Borrar la cota recién creada (`Planos_Cotas_Borrar`)
    TEST_P16_ASSERT(app.execute_command("Planos_Cotas_Borrar"));
    TEST_P16_ASSERT(app.apply_exact_coordinate_input({8.0, 0.0, 0.0}, false));
    TEST_P16_ASSERT(app.dimensions().dimensions().size() == dims_before);

    // Copia múltiple (`copia_multiple`) con vector de traslación Δ = (0, 20, 0) m
    const std::size_t bars_before_copy = app.obra().estructura().barras.size();
    TEST_P16_ASSERT(app.execute_command("copia_multiple"));
    TEST_P16_ASSERT(app.apply_exact_coordinate_input({0.0, 0.0, 0.0}, false));
    TEST_P16_ASSERT(app.apply_exact_coordinate_input({0.0, 20.0, 0.0}, false));
    TEST_P16_ASSERT(app.obra().estructura().barras.size() == bars_before_copy * 2);

    // Deshacer la copia múltiple
    TEST_P16_ASSERT(app.undo_last_action());
    TEST_P16_ASSERT(app.obra().estructura().barras.size() == bars_before_copy);

    // =========================================================================
    // 3. A-044: Diálogo Modal de Curva de Capacidad Pushover N2 (`PO_curva_capacidad`),
    //    Listado de Modos de Vibración (`Calculo_listado_modos_vibracion`), Visor de
    //    Incidencias (`Calculo_mostrar_errores`), Resistencia al Fuego y Diafragmas
    // =========================================================================
    TEST_P16_ASSERT(app.execute_command("PO_curva_capacidad"));
    TEST_P16_ASSERT(app.active_modal_dialog() == ActiveModalDialog::PushoverCapacidad);
    TEST_P16_ASSERT(!app.dlg_pushover_capacidad().resultado().curva_capacidad.empty());
    TEST_P16_ASSERT(app.dlg_pushover_capacidad().resultado().cortante_maximo_vmax_kn > 0.0);
    TEST_P16_ASSERT(app.dlg_pushover_capacidad().resultado().desplazamiento_ultimo_du_m > 0.0);
    TEST_P16_ASSERT(app.confirm_pushover_capacidad_dialog());
    TEST_P16_ASSERT(app.active_modal_dialog() == ActiveModalDialog::None);

    // Listado de modos de vibración y visor de incidencias
    TEST_P16_ASSERT(app.execute_command("Calculo_listado_modos_vibracion"));
    TEST_P16_ASSERT(app.last_exported_payload().find("MODOS DE VIBRACIÓN") != std::string::npos);
    TEST_P16_ASSERT(app.execute_command("Calculo_mostrar_errores"));
    TEST_P16_ASSERT(app.last_exported_payload().find("VISOR DE INCIDENCIAS") != std::string::npos);

    // Diálogo modal de Resistencia al Fuego (`Resistencia_Fuego_Datos_Comprobacion`)
    TEST_P16_ASSERT(app.execute_command("Resistencia_Fuego_Datos_Comprobacion"));
    TEST_P16_ASSERT(app.active_modal_dialog() == ActiveModalDialog::ResistenciaFuego);
    app.dlg_resistencia_fuego().set_clase_resistencia("R 90");
    app.dlg_resistencia_fuego().set_caras_expuestas(3);
    app.dlg_resistencia_fuego().set_espesor_revestimiento_mm(2.5);
    TEST_P16_ASSERT(app.confirm_resistencia_fuego_dialog());
    TEST_P16_ASSERT(app.obra().datos_generales().clase_resistencia_fuego == "R 90");
    TEST_P16_ASSERT(app.obra().datos_generales().resistencia_al_fuego_activa);

    // Diafragmas rígidos (`opc_diafragmas`)
    TEST_P16_ASSERT(app.execute_command("opc_diafragmas"));

    // =========================================================================
    // 4. A-045: Diálogo Modal de Opciones y Tablas de Armado de Cimentación
    //    (`opciones_recubrimientos`, `tablas_armado_zapatas_aisladas`) y Límites
    //    Poligonales de Medianería (`crear_limite_por_puntos`, `borrar_limite`)
    // =========================================================================
    app.switch_solapa(model::SolapaActiva::Cimentacion);
    TEST_P16_ASSERT(app.execute_command("generar_zapatas_y_vigas"));
    TEST_P16_ASSERT(!app.last_foundation_model().zapatas.empty());

    TEST_P16_ASSERT(app.execute_command("opciones_recubrimientos"));
    TEST_P16_ASSERT(app.active_modal_dialog() == ActiveModalDialog::OpcionesCimentacion);
    app.dlg_opciones_cimentacion().opciones_mut().recubrimiento_inferior_mm = 60.0;
    app.dlg_opciones_cimentacion().opciones_mut().porcentaje_mermas_acero = 12.0;
    TEST_P16_ASSERT(!app.dlg_opciones_cimentacion().tabla_zapatas().empty());
    TEST_P16_ASSERT(!app.dlg_opciones_cimentacion().tabla_vigas().empty());
    TEST_P16_ASSERT(app.confirm_opciones_cimentacion_dialog());
    TEST_P16_ASSERT(std::abs(app.last_foundation_model().opciones.recubrimiento_inferior_mm - 60.0) < 1e-6);

    // Introducir límite poligonal de medianería (`crear_limite_por_puntos`) que recorta zapatas en X >= 0
    TEST_P16_ASSERT(app.execute_command("crear_limite_por_puntos"));
    TEST_P16_ASSERT(app.apply_exact_coordinate_input({0.0, -5.0, 0.0}, false));
    TEST_P16_ASSERT(app.apply_exact_coordinate_input({20.0, -5.0, 0.0}, false));
    TEST_P16_ASSERT(app.apply_exact_coordinate_input({20.0, 20.0, 0.0}, false));
    TEST_P16_ASSERT(app.apply_exact_coordinate_input({0.0, 20.0, 0.0}, false));
    TEST_P16_ASSERT(app.handle_viewport_right_click()); // Cierra el polígono de límite y recorta zapatas
    TEST_P16_ASSERT(app.obra().cimentacion().limites.size() == 1);

    // Igualar zapatas (`igualar_elemento`) y borrar límite (`borrar_limite`)
    TEST_P16_ASSERT(app.execute_command("igualar_elemento"));
    TEST_P16_ASSERT(app.apply_exact_coordinate_input({0.0, 0.0, 0.0}, false));
    TEST_P16_ASSERT(app.execute_command("borrar_limite"));
    TEST_P16_ASSERT(app.apply_exact_coordinate_input({0.0, 0.0, 0.0}, false));
    TEST_P16_ASSERT(app.obra().cimentacion().limites.empty());
}
