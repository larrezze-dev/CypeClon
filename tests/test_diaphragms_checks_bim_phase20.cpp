#include "gui/app_window.hpp"

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>

namespace {

void check_p20(bool cond, const char* expr, const char* file, int line) {
    if (!cond) {
        std::cerr << "[FAIL Phase 20] " << file << ":" << line << " -> " << expr << "\n";
        std::exit(1);
    }
}

#define TEST_P20_ASSERT(expr) check_p20((expr), #expr, __FILE__, __LINE__)

} // namespace

void run_diaphragms_checks_bim_phase20_tests() {
    using namespace cypeclon;
    using namespace cypeclon::gui;

    AppWindow app;
    app.load_default_demo_project();

    // =========================================================================
    // 1. A-055 (`P-21.1` / `T-040`): Diálogo Modal Interactivo de Gestión de
    //    Diafragmas Rígidos de Planta y Ligaduras de Desplazamiento entre Nudos
    //    (`opc_diafragmas`, `mod_ed_diafragma_nudo`, `gen_diafrags`, `Nudo_Ligaduras`)
    // =========================================================================
    TEST_P20_ASSERT(app.execute_command("opc_diafragmas"));
    TEST_P20_ASSERT(app.active_modal_dialog() == ActiveModalDialog::DiafragmasYLigaduras);
    TEST_P20_ASSERT(app.dlg_diafragmas_y_ligaduras().active_tab_index() == 0);
    TEST_P20_ASSERT(!app.obra().estructura().diafragmas.empty());

    // 1.1 Consulta de Centro de Masas (CM) y Centro de Rigidez (CR) del diafragma activo
    const auto cm_info = app.dlg_diafragmas_y_ligaduras().consultar_centro_masas_y_rigidez(app.obra());
    TEST_P20_ASSERT(cm_info.diafragma_id != 0);
    TEST_P20_ASSERT(cm_info.masa_total_planta_t > 0.0);
    TEST_P20_ASSERT(cm_info.rigidez_lateral_kx_kn_m > 0.0);
    TEST_P20_ASSERT(cm_info.rigidez_lateral_ky_kn_m > 0.0);

    // 1.2 Crear un nuevo diafragma rígido en cota Z = 8.00 m, añadir y desvincular nudo, editar y borrar
    const std::size_t diaf_count_before = app.obra().estructura().diafragmas.size();
    const std::uint32_t new_diaf_id = app.dlg_diafragmas_y_ligaduras().crear_diafragma_a_cota_z(
        app.obra_mut(), "Forjado Cumbrera +8.00 m", 8.00);
    TEST_P20_ASSERT(new_diaf_id != 0);
    TEST_P20_ASSERT(app.obra().estructura().diafragmas.size() >= diaf_count_before);

    // Añadir nudo explícito al diafragma y desvincularlo
    TEST_P20_ASSERT(app.dlg_diafragmas_y_ligaduras().anadir_nudos_a_diafragma(app.obra_mut(), new_diaf_id, {1}) == 1);
    TEST_P20_ASSERT(app.dlg_diafragmas_y_ligaduras().desvincular_nudos_de_diafragma(app.obra_mut(), new_diaf_id, {1}) == 1);

    // Editar nombre/cota del diafragma creado
    TEST_P20_ASSERT(app.dlg_diafragmas_y_ligaduras().editar_diafragma_por_id(
        app.obra_mut(), new_diaf_id, "Diafragma Editado +8.00 m", 8.00, true));

    // 1.3 Pestaña 2: Ligaduras de desplazamiento entre conjuntos de nudos (`Nudo_Ligaduras`)
    TEST_P20_ASSERT(app.execute_command("Nudo_Ligaduras"));
    TEST_P20_ASSERT(app.active_modal_dialog() == ActiveModalDialog::DiafragmasYLigaduras);
    TEST_P20_ASSERT(app.dlg_diafragmas_y_ligaduras().active_tab_index() == 1);

    const std::size_t lig_before = app.obra().estructura().ligaduras.size();
    app.dlg_diafragmas_y_ligaduras().set_nombre_ligadura("Ligadura Pórtico 1 (dX, dY, dZ)");
    app.dlg_diafragmas_y_ligaduras().set_componentes_ligadura(true, true, true);
    const std::uint32_t lig_id = app.dlg_diafragmas_y_ligaduras().crear_ligadura_desplazamiento(app.obra_mut(), {2, 3, 4});
    TEST_P20_ASSERT(lig_id != 0);
    TEST_P20_ASSERT(app.obra().estructura().ligaduras.size() == lig_before + 1);
    TEST_P20_ASSERT(app.obra().estructura().ligaduras.back().ligar_dx);
    TEST_P20_ASSERT(app.obra().estructura().ligaduras.back().ligar_dy);
    TEST_P20_ASSERT(app.obra().estructura().ligaduras.back().ligar_dz);
    TEST_P20_ASSERT(app.obra().estructura().ligaduras.back().nudo_ids.size() == 3);

    // Editar ligadura desactivando dZ y luego eliminarla
    TEST_P20_ASSERT(app.dlg_diafragmas_y_ligaduras().editar_ligadura_por_id(
        app.obra_mut(), lig_id, "Ligadura Editada XY", {2, 3, 4}, true, true, false));
    TEST_P20_ASSERT(!app.obra().estructura().ligaduras.back().ligar_dz);
    TEST_P20_ASSERT(app.dlg_diafragmas_y_ligaduras().borrar_ligadura_por_id(app.obra_mut(), lig_id));
    TEST_P20_ASSERT(app.obra().estructura().ligaduras.size() == lig_before);

    TEST_P20_ASSERT(app.confirm_diafragmas_y_ligaduras_dialog());
    TEST_P20_ASSERT(app.active_modal_dialog() == ActiveModalDialog::None);

    // =========================================================================
    // 2. A-056 (`P-21.2` / `T-041`): Diálogo Modal Interactivo de Comprobación
    //    Normativa ELU/ELS/Fuego por Barra, Selección de Perfil en Serie y
    //    Listado Justificado Artículo por Artículo (`Calculo_comprueba_elementos`)
    // =========================================================================
    // Activar resistencia al fuego para verificar también el artículo de fuego en el desglose
    app.obra_mut().datos_generales_mut().resistencia_al_fuego_activa = true;
    app.obra_mut().datos_generales_mut().clase_resistencia_fuego = "R 60";

    TEST_P20_ASSERT(app.execute_command("Calculo_comprueba_elementos"));
    TEST_P20_ASSERT(app.active_modal_dialog() == ActiveModalDialog::ComprobacionBarraDetallada);

    auto& dlg_cmp = app.dlg_comprobacion_barra_detallada();
    TEST_P20_ASSERT(dlg_cmp.barra_activa_id() != 0);
    TEST_P20_ASSERT(!dlg_cmp.tabla_perfiles_serie().empty());
    TEST_P20_ASSERT(!dlg_cmp.articulos_comprobacion().empty());

    // 2.1 Verificar presencia de comprobaciones artículo por artículo:
    //     ESBELTEZ, CLASE_SECCION (1-4), axil, cortante, momento flector/pandeo lateral, torsión,
    //     interacción N+My+Mz+V, pandeo (chi_y, chi_z), flecha ELS y resistencia al fuego
    TEST_P20_ASSERT(dlg_cmp.find_articulo("ESBELTEZ") != nullptr);
    TEST_P20_ASSERT(dlg_cmp.find_articulo("CLASE_SECCION") != nullptr);
    TEST_P20_ASSERT(dlg_cmp.find_articulo("AXIL_TRACCION") != nullptr);
    TEST_P20_ASSERT(dlg_cmp.find_articulo("PANDEO_COMPRESION") != nullptr);
    TEST_P20_ASSERT(dlg_cmp.find_articulo("CORTANTE") != nullptr);
    TEST_P20_ASSERT(dlg_cmp.find_articulo("PANDEO_LATERAL") != nullptr);
    TEST_P20_ASSERT(dlg_cmp.find_articulo("TORSION") != nullptr);
    TEST_P20_ASSERT(dlg_cmp.find_articulo("INTERACCION_N_MY_MZ") != nullptr);
    TEST_P20_ASSERT(dlg_cmp.find_articulo("FLECHA_ELS") != nullptr);
    TEST_P20_ASSERT(dlg_cmp.find_articulo("INCENDIO_ACERO") != nullptr);

    // 2.2 Verificar ordenación de la tabla de perfiles de la serie por peso y por aprovechamiento
    dlg_cmp.ordenar_tabla_serie(DialogoComprobacionBarraDetallada::CriterioOrdenTablaSerie::PorPeso);
    TEST_P20_ASSERT(dlg_cmp.criterio_orden_serie() == DialogoComprobacionBarraDetallada::CriterioOrdenTablaSerie::PorPeso);
    if (dlg_cmp.tabla_perfiles_serie().size() >= 2) {
        TEST_P20_ASSERT(dlg_cmp.tabla_perfiles_serie().front().peso_kg_m <=
                        dlg_cmp.tabla_perfiles_serie().back().peso_kg_m + 1e-6);
    }
    dlg_cmp.ordenar_tabla_serie(DialogoComprobacionBarraDetallada::CriterioOrdenTablaSerie::PorAprovechamiento);
    TEST_P20_ASSERT(dlg_cmp.criterio_orden_serie() == DialogoComprobacionBarraDetallada::CriterioOrdenTablaSerie::PorAprovechamiento);

    // 2.3 Verificar visor de listado justificado extenso con fórmulas y valores sustituidos
    TEST_P20_ASSERT(dlg_cmp.listado_justificado_texto().find("LISTADO JUSTIFICADO DE COMPROBACIONES") != std::string::npos);
    TEST_P20_ASSERT(dlg_cmp.listado_justificado_texto().find("Fórmula") != std::string::npos);

    // 2.4 Navegar a barra siguiente/anterior y asignar directamente un perfil de la serie a la barra y a su agrupación
    const std::uint32_t bar1_id = dlg_cmp.barra_activa_id();
    TEST_P20_ASSERT(dlg_cmp.barra_siguiente(app.obra_mut(), app.last_solver_summary()));
    TEST_P20_ASSERT(dlg_cmp.barra_activa_id() != bar1_id);
    TEST_P20_ASSERT(dlg_cmp.barra_anterior(app.obra_mut(), app.last_solver_summary()));
    TEST_P20_ASSERT(dlg_cmp.barra_activa_id() == bar1_id);

    // Agrupar barras B1 y B2 y asignar un perfil de la serie con `aplicar_a_agrupacion = true`
    app.obra_mut().agrupar_barras({1, 2}, "Pilares Portico 1");
    dlg_cmp.seleccionar_barra_por_id(app.obra_mut(), app.last_solver_summary(), 1);
    dlg_cmp.ordenar_tabla_serie(DialogoComprobacionBarraDetallada::CriterioOrdenTablaSerie::PorPeso);
    const std::size_t target_idx = dlg_cmp.tabla_perfiles_serie().size() - 1;
    const std::string expected_prof = dlg_cmp.tabla_perfiles_serie()[target_idx].perfil_referencia;
    dlg_cmp.set_selected_perfil_serie_index(target_idx);
    dlg_cmp.set_aplicar_a_agrupacion(true);
    TEST_P20_ASSERT(dlg_cmp.asignar_perfil_a_barra_o_agrupacion(app.obra_mut(), app.last_solver_summary()));
    TEST_P20_ASSERT(app.obra().find_barra(1)->perfil == expected_prof);
    TEST_P20_ASSERT(app.obra().find_barra(2)->perfil == expected_prof);

    TEST_P20_ASSERT(app.confirm_comprobacion_barra_detallada_dialog());
    TEST_P20_ASSERT(app.active_modal_dialog() == ActiveModalDialog::None);

    // =========================================================================
    // 3. A-057 (`P-21.3` / `T-042`): Diálogo Modal Interactivo de Vinculación,
    //    Actualización y Compartición con BIMserver.center (`vincular_bim`,
    //    `desvincular_BIM`, `actualizar_bim`, `exportar_bim`, `bimcenter.dll`, `bimifc.dll`)
    // =========================================================================
    TEST_P20_ASSERT(app.execute_command("vincular_bim"));
    TEST_P20_ASSERT(app.active_modal_dialog() == ActiveModalDialog::BimServerCenter);

    auto& dlg_bim = app.dlg_bim_server_center();
    TEST_P20_ASSERT(dlg_bim.vinculado_a_proyecto_bim());
    TEST_P20_ASSERT(!dlg_bim.aportaciones_proyecto().empty());

    // 3.1 Desvincular y volver a crear/vincular proyecto OpenBIM en BIMserver.center
    TEST_P20_ASSERT(app.execute_command("desvincular_BIM"));
    TEST_P20_ASSERT(!dlg_bim.vinculado_a_proyecto_bim());

    TEST_P20_ASSERT(!dlg_bim.crear_nuevo_proyecto_bim("NaveIndustrial2027_OpenBIM", "Proyecto Colaborativo CYPE 3D 2027").empty());
    TEST_P20_ASSERT(dlg_bim.vinculado_a_proyecto_bim());
    TEST_P20_ASSERT(dlg_bim.vincular_modelo_iniciador_ifc(app.obra_mut(), "IFC_Iniciador_Arquitectura_2027.ifc", false));
    TEST_P20_ASSERT(dlg_bim.ruta_ifc_iniciador() == "IFC_Iniciador_Arquitectura_2027.ifc");

    // 3.2 Consultar y sincronizar cambios de aportaciones (`actualizar_bim`)
    const std::size_t sync_count = dlg_bim.consultar_y_sincronizar_aportaciones(app.obra_mut());
    TEST_P20_ASSERT(sync_count >= 1);
    for (const auto& ap : dlg_bim.aportaciones_proyecto()) {
        TEST_P20_ASSERT(!ap.tiene_cambios_pendientes);
    }

    // 3.3 Exportar y compartir paquete OpenBIM simultáneo (`IFC4` + `glTF 2.0` + `PDF`) en directorio del proyecto (`exportar_bim`)
    const std::filesystem::path bim_test_dir = std::filesystem::current_path() / "build" / "bimserver_test_phase20";
    dlg_bim.set_directorio_exportacion(bim_test_dir);
    dlg_bim.set_version_esquema_ifc(io::VersionEsquemaIfc::IFC4_ADD2_TC1);
    dlg_bim.set_incluir_modelo_3d_gltf(true);
    dlg_bim.set_incluir_memoria_calculo_pdf(true);

    TEST_P20_ASSERT(app.confirm_bim_server_center_dialog(true));
    TEST_P20_ASSERT(app.active_modal_dialog() == ActiveModalDialog::None);

    const auto& pkg = dlg_bim.ultimo_paquete_exportado();
    TEST_P20_ASSERT(pkg.exito);
    TEST_P20_ASSERT(pkg.bytes_totales_escritos > 300);
    TEST_P20_ASSERT(pkg.payload_ifc.find("IFC4") != std::string::npos);
    TEST_P20_ASSERT(pkg.payload_gltf.find("\"asset\"") != std::string::npos);
    TEST_P20_ASSERT(pkg.payload_memoria_pdf.find("%PDF-") != std::string::npos);
    TEST_P20_ASSERT(std::filesystem::exists(pkg.ruta_ifc));
    TEST_P20_ASSERT(std::filesystem::exists(pkg.ruta_gltf));
    TEST_P20_ASSERT(std::filesystem::exists(pkg.ruta_memoria_pdf));

    // Limpiar directorio temporal de prueba OpenBIM
    std::error_code ec;
    std::filesystem::remove_all(bim_test_dir, ec);
}
