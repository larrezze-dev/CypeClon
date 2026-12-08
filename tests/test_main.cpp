#include "core/memory.hpp"
#include "core/string_utils.hpp"

#include <cstdlib>
#include <iostream>
#include <stdexcept>

// Declaraciones de suites de prueba de Fases 1 a 10
void run_math_tests();
void run_units_tests();
void run_io_undoredo_tests();
void run_gui_phase2_tests();
void run_cad_phase3_tests();
void run_codes_phase4_tests();
void run_structure_phase5_tests();
void run_shells_loads_phase6_7_tests();
void run_solver_phase8_tests();
void run_design_phase9_tests();
void run_results_phase10_tests();
void run_connections_phase11_tests();
void run_foundation_phase12_tests();
void run_reports_bim_phase13_tests();
void run_interactive_cad_phase14_tests();
void run_editors_ed3_phase15_tests();
void run_phase16_ribbon_cad_pushover_tests();
void run_phase17_selection_shells_anim_tests();
void run_labels_levels_drawings_phase18_tests();
void run_mdi_groups_reports_phase19_tests();
void run_diaphragms_checks_bim_phase20_tests();
void run_loadcases_dxf_modal_buckling_phase21_tests();
void run_nonlinear_incidents_pilecaps_phase22_tests();
void run_panels_surface_loads_phase23_tests();
void run_composite_slabs_joists_beams_phase24_tests();

namespace {

void check(bool cond, const char* expr, const char* file, int line) {
    if (!cond) {
        std::cerr << "[FAIL] " << file << ":" << line << " -> " << expr << "\n";
        std::exit(1);
    }
}

#define TEST_ASSERT(expr) check((expr), #expr, __FILE__, __LINE__)

void run_memory_and_string_tests() {
    using namespace cypeclon::core;

    MemoryTracker::inicia();
    const std::size_t base_bytes = MemoryTracker::memoria_actual_programa();

    int* arr = static_cast<int*>(MemoryTracker::callocate(16, sizeof(int), "test_arr"));
    TEST_ASSERT(arr != nullptr);
    TEST_ASSERT(MemoryTracker::es_memoria_reservada_valida(arr));
    TEST_ASSERT(MemoryTracker::msize(arr) == 16 * sizeof(int));
    TEST_ASSERT(MemoryTracker::memoria_actual_programa() == base_bytes + 16 * sizeof(int));

    arr = static_cast<int*>(MemoryTracker::reallocate(arr, 32 * sizeof(int), "test_arr_realloc"));
    TEST_ASSERT(arr != nullptr);
    TEST_ASSERT(MemoryTracker::msize(arr) == 32 * sizeof(int));

    MemoryTracker::free_pp(&arr);
    TEST_ASSERT(arr == nullptr);
    TEST_ASSERT(MemoryTracker::memoria_actual_programa() == base_bytes);

    // Pruebas de cypestr / StringUtils
    TEST_ASSERT(StringUtils::trim("   CYPE 3D 2027 \t\n ") == "CYPE 3D 2027");
    TEST_ASSERT(StringUtils::collapse_whitespace("  Acero   laminado   S275  ") == "Acero laminado S275");
    TEST_ASSERT(StringUtils::equals_ignore_case("Eurocodigo 3", "EUROCODIGO 3"));
    TEST_ASSERT(StringUtils::strip_accents("Cimentación y Hormigón") == "Cimentacion y Hormigon");

    const auto parts = StringUtils::split("IPE 200, HEB 300, UPN 140", ',', true);
    TEST_ASSERT(parts.size() == 3 && parts[0] == "IPE 200" && parts[1] == "HEB 300" && parts[2] == "UPN 140");

    const std::wstring wide = StringUtils::utf8_to_wide("Cálculo de Láminas");
    TEST_ASSERT(!wide.empty());
    TEST_ASSERT(StringUtils::wide_to_utf8(wide) == "Cálculo de Láminas");

    const std::uint8_t raw_bytes[] = {0x43, 0x59, 0x50, 0x45, 0x33, 0x44};
    const std::string hex = StringUtils::to_hex(raw_bytes, true);
    TEST_ASSERT(hex == "435950453344");
    const auto decoded_hex = StringUtils::from_hex(hex);
    TEST_ASSERT(decoded_hex.size() == 6 && decoded_hex[0] == 0x43 && decoded_hex[5] == 0x44);

    const std::string b64 = StringUtils::to_base64(raw_bytes);
    const auto decoded_b64 = StringUtils::from_base64(b64);
    TEST_ASSERT(decoded_b64.size() == 6 && decoded_b64[1] == 0x59 && decoded_b64[4] == 0x33);
}

} // namespace

int main() {
    std::cout << "=== Ejecutando Suite de Pruebas Unitarias CypeClon (Fases 1, 2, 3 y 4) ===" << std::endl;
    run_memory_and_string_tests();
    std::cout << "[PASS] cypemem + cypestr" << std::endl;

    run_math_tests();
    std::cout << "[PASS] cypemath + ejes2d + geometria 2D/3D" << std::endl;

    run_units_tests();
    std::cout << "[PASS] unidades + cypeud + cyudconf (SI / MKS / Imperial)" << std::endl;

    run_io_undoredo_tests();
    std::cout << "[PASS] cypesave (Binario + JSON) + undoredo + Obra + Octree3d" << std::endl;

    run_gui_phase2_tests();
    std::cout << "[PASS] Fase 2 GUI: entograf + componen + panelwin + ribbon + entomenu + ed3dlib + planocim" << std::endl;

    run_cad_phase3_tests();
    std::cout << "[PASS] Fase 3 CAD/MDI: dispoMDI + pndibposecam + ebaobcap + dxflib + cyplanobj + cyhlr + vistas3d" << std::endl;

    run_codes_phase4_tests();
    std::cout << "[PASS] Fase 4 Normas/Materiales/Acciones/Porticos: cypenorma + datmater + sestlim + combs + sismo + veviento + rstfuego + ed3genport" << std::endl;

    run_structure_phase5_tests();
    std::cout << "[PASS] Fase 5 Nudos/Barras/Perfiles/Pandeo/Flecha/Pilares/Vigas: calcesf + bibperf3 + seccion + elements + compflecha + pushover + pilares + porvigas + discap" << std::endl;

    run_shells_loads_phase6_7_tests();
    std::cout << "[PASS] Fase 6 y Fase 7 Laminas/Panyos/Cargas: calcmef + calcmallad3d + visesf3d + panyos3d + ed3mnucar + ghipocal" << std::endl;

    run_solver_phase8_tests();
    std::cout << "[PASS] Fase 8 Solver Matricial 3D, MEF, Modal, P-Delta, No Lineal, Pandeo Global y Pushover: cypematr + frontlib + calcesf + cyopensees + sismocal + pushover" << std::endl;

    run_design_phase9_tests();
    std::cout << "[PASS] Fase 9 Comprobacion ELU/ELS/Fuego, Dimensionamiento Optimo y Editores H.A.: compsec + cspncomp + normamet + perfil2 + gestcomp + rstfuego + pilares + pilararm + visesfpil + porvigas + seccviga + comphorm" << std::endl;

    run_results_phase10_tests();
    std::cout << "[PASS] Fase 10 Consulta Grafica de Resultados 3D (Deformada, Animacion, Diagramas, Cursores, Isovalores, Isolineas, Reacciones y Aprovechamiento): visesf3d + isolin + modanres3d" << std::endl;

    run_connections_phase11_tests();
    std::cout << "[PASS] Fase 11 Uniones Soldadas y Atornilladas + Placas de Anclaje: placancl + pneleme + uniones + unionbase + unionbase2 + bimjsunion" << std::endl;

    run_foundation_phase12_tests();
    std::cout << "[PASS] Fase 12 Solapa Cimentacion (Zapatas H.A./H.M., Encepados, Pilotes, Micropilotes, Vigas de Atado y Centradoras, Limites y Despiece 3D): planocim + arranque + zptipos + encepado + pilotes + micropilotes + vigacim" << std::endl;

    run_reports_bim_phase13_tests();
    std::cout << "[PASS] Fase 13 Listados, Mediciones, Planos 2D/3D, Detalles Constructivos e Interoperabilidad BIM/CAD (PDF/DOCX/RTF/HTML/TXT/CSV, DXF/SVG, IFC2x3/IFC4, glTF 2.0, CIS/2, Tekla, TecnoMETAL): listados + plalist + cypedocu + mppzperf + csvlib + enplanos + dibbase + undxf + imporstr + bimifc + cytekla + cypecis2 + cytecnometal" << std::endl;

    run_interactive_cad_phase14_tests();
    std::cout << "[PASS] Fase 14 (A-035 a A-039) Dibujo y Edicion Interactiva 3D en OpenGL (Nudos, Barras rubber-band, Laminas, Panyos, Zapatas, Encepados, Vigas de atado/centradoras, Snaps 3D, Cuadro Exacto X,Y,Z, Generador de Porticos, Consulta Resultados 3D y Exportacion a Disco)" << std::endl;

    run_editors_ed3_phase15_tests();
    std::cout << "[PASS] Fase 15 (A-040 y A-041) Editores Modales Interactivos de Pilares H.A. (N-My-Mz/Bresler), Vigas/Porticos H.A. (As,nec vs As,disp, wk, Branson), Uniones Metalicas (M-phi, Sj, despiece 3D), Gestion de Proyectos .ed3, Menu Contextual 3D y Cursor Puntual de Barras" << std::endl;

    run_phase16_ribbon_cad_pushover_tests();
    std::cout << "[PASS] Fase 16 (A-042 a A-045) Submenus Desplegables del Ribbon, Undo/Redo Transaccional en Vivo, Transformaciones CAD 3D (Mover/Copiar/Girar/Simetria/Cotas/Rejilla), Curva de Capacidad Pushover N2 + ADRS + Rotulas, Resistencia al Fuego y Opciones/Tablas/Limites Poligonales de Cimentacion" << std::endl;

    run_phase17_selection_shells_anim_tests();
    std::cout << "[PASS] Fase 17 (A-046 a A-048) Seleccion por Rectangulo Ventana/Captura en Lienzo 3D y Operaciones por Lotes, Dialogos Modales de Propiedades de Laminas MEF y Biblioteca de Perfiles/Catalogos de Fabricantes, Animacion Armonica en Tiempo Real de Deformada/Modos y Gestion de Capas/Referencias 3D" << std::endl;

    run_labels_levels_drawings_phase18_tests();
    std::cout << "[PASS] Fase 18 (A-049 a A-051) Renderizado en Tiempo Real de Etiquetas/Referencias 3D y Coloreado por Capas, Dialogos Modales de Niveles/Plantas y Cuadros de Tirantes/Rotulas Plasticas FEMA 356, y Compositor/Previsualizacion de Planos de Obra y Mediciones" << std::endl;

    run_mdi_groups_reports_phase19_tests();
    std::cout << "[PASS] Fase 19 (A-052 a A-054) Dialogos Modales de Ventanas 2D/3D MDI y Planos de Trabajo (dispoMDI), Piezas Continuas/Agrupaciones/Grupos de Flecha (compflecha) y Configurador de Listados de Obra por Capitulos (12 capitulos + PDF/DOCX/RTF/HTML/TXT/CSV)" << std::endl;

    run_diaphragms_checks_bim_phase20_tests();
    std::cout << "[PASS] Fase 20 (A-055 a A-057) Dialogos Modales de Diafragmas Rigidos de Planta y Ligaduras de Nudos (CM/CR), Comprobacion ELU/ELS/Fuego por Barra + Seleccion en Serie + Listado Articulo por Articulo (compsec/perfil2) y Sincronizacion/Exportacion OpenBIM con BIMserver.center (IFC4 + glTF 2.0 + PDF)" << std::endl;

    run_loadcases_dxf_modal_buckling_phase21_tests();
    std::cout << "[PASS] Fase 21 (A-058 a A-060) Dialogos Modales de Gestion de Hipotesis Adicionales/Simultaneidad y Combinaciones ELU/ELS (ghipocal/sestlim/combs), Plantillas DXF/DWG 2D/3D de Referencia y Escalas/Filtro de Cargas (dxflib/cyplanobj) y Analisis Sismico Dinamico Modal Espectral + Estabilidad Global/Pandeo Lineal (sismocal/cyopensees)" << std::endl;

    run_nonlinear_incidents_pilecaps_phase22_tests();
    std::cout << "[PASS] Fase 22 (A-061 a A-063) Dialogos Modales de Combinaciones No Lineales (P-Delta/Tirantes/Levantamiento) + Grupos de Pandeo + Coeficientes Beta de Wood (combsanl/elements), Visor Global de Incidencias/Errores + Empresillado (gestcomp/piezamet) y Opciones/Agrupacion/Busqueda de Uniones + Editor Avanzado de Encepados sobre 1..9 Pilotes/Micropilotes y Vigas Centradoras (uniones/compencep/encepado/pilotes/micropilotes/vigacim)" << std::endl;

    run_panels_surface_loads_phase23_tests();
    std::cout << "[PASS] Fase 23 COMPLETA (A-064 a A-066) Flujo CAD 100% Fiel y Visualizacion OpenGL 3D de Panyos/Laminas/Cargas Superficiales + Viento 3D Global Zonificado (A-E/F-J) y Efectos Orograficos Direccionales + Nieve 3D Global, Ventisqueros (Limahoyas/Saltos/Petos), Manguito de Hielo, Lluvia y Base Geografica Municipal (panyos3d/veviento/vientoorog/ec1/ctesebas/asce/pobesp/bpzonmap)" << std::endl;

    run_composite_slabs_joists_beams_phase24_tests();
    std::cout << "[PASS] Fase 24 (A-067) Forjados de Chapa Colaborante (Fase de Ejecucion/Sopandas y Fase Mixta EN 1994-1-1 / SDI), Forjados de Viguetas Metalicas / Open-Web Steel Joists SJI y Vigas Mixtas Acero-Hormigon con Pernos Conectores Nelson (forchapa + viguejst + vgmixta)" << std::endl;

    std::cout << "=== TODAS LAS PRUEBAS DE FASES 1 A 24 SUPERADAS CON EXITO ===" << std::endl;
    return 0;
}
