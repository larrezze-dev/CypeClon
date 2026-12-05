# Especificación Exhaustiva de Capacidades Comerciales de CYPE 3D 2027 (Auditoría Profunda REA)

Este documento recoge la ingeniería inversa exhaustiva realizada con el servidor MCP **`rea`** (`rea-agents` v7.0.0 + Ghidra 12.2) sobre la instalación comercial completa en `C:\_MyFiles\Coding\CYPE 3D` (**682 entradas: 673 DLLs PE32+ x86_64, 5 ejecutables `.exe`, 2 `.dat`, 1 `.ins`, 1 `.json`**), con el objetivo de garantizar que **ninguna capacidad, algoritmo, normativa, tipología constructiva, flujo CAD ni formato de interoperabilidad del programa original quede fuera de los requerimientos de `CypeClon`**.

---

## 1. Registro de Evidencia REA (`Finding Ledger`)

| Subsistema | Binarios Inspeccionados (`C:\_MyFiles\Coding\CYPE 3D`) | Evidence IDs REA | Tipo de Evidencia | Cobertura |
| :--- | :--- | :--- | :--- | :--- |
| **Inventario Global y Grafo de Carga** | Directorio raíz (682 ficheros), `e3dcomun.dll`, `ed3dlib.dll`, `planocim.dll`, `m_ed3dexe.dll` | `ev_834b961e...`, `ev_f1ba5593...`, `ev_a5003544...`, `ev_3b474a6b...` (`ev_11331811...`) | `inspect_desktop_application`, `inspect_pe_imports`, `inspect_native_exports` | Completa (124 delay-imports en `e3dcomun.dll`, 155 en `ed3dlib.dll`, 74 en `planocim.dll`, 392 exports en `ed3dlib.dll`) |
| **Paños de Carga y Reparto Superficial** | `panyos3d.dll` (72 exports), `ed3dlib.dll` (`ed3mnucar.c`) | `ev_a99712a1...`, `ev_ed127309...`, `ev_cee7e881...`, `ev_d5365136...`, `ev_184e8b5d...` | `inspect_native_exports` + Ghidra `procedure_pseudo_code` | Completa (72/72 exports + decompilación de `p3dcalsup_nousar_append_cargas_lineales_a_barras_panyo`, `p3dcarsup_presiones_viento`, `p3dcarsup_puntos3d_en_panyo_cubierta`, `p3dcalc_carga_lineal_equivalente`) |
| **Acción Climática: Viento, Orografía, Nieve y Municipios** | `veviento.dll` (31), `compviento.dll` (193), `vientoorog.dll` (189), `frnv.dll` (164), `ec1.dll` (339), `asce.dll` (296), `pobesp.dll` (128) | `ev_f5f7beed...`, `ev_88977ad0...`, `ev_8a66dab7...`, `ev_3367072e...`, `ev_a13eba77...`, `ev_cb1b68ca...`, `ev_909a15b9...` | `inspect_native_exports` + `inspect_analysis_view` | Completa (1.340 funciones exportadas analizadas) |
| **Elementos Mixtos, Forjados Colaborantes, Joists y Secciones Genéricas** | `forchapa.dll` (82), `vgmixta.dll` (54), `comppilmix.dll` (46), `viguejst.dll` (42), `secgenelelin.dll` (86), `seccion.dll` (1.414) | `ev_cf1b443d...`, `ev_be5d1de9...`, `ev_4565d60a...`, `ev_c297393c...`, `ev_e7e60ac2...`, `ev_8082294e...` | `inspect_native_exports` + `inspect_analysis_view` | Completa |
| **Normativas Internacionales (Acero, Conformados, H.A., Madera, Aluminio, Sismo)** | `cypenorma.dll` (148), `normamet.dll` (87), `aisc05.dll` (55), `aisc341comp.dll` (38), `aisigen.dll` (68), `comphorm.dll` (236), `acicomp.dll` (482), `cenudhaec.dll` (21), `ndscomp.dll` (24), `sismo.dll` (352) | `ev_2a4eeb7e...`, `ev_0098e58b...`, `ev_cac72cda...`, `ev_545594cc...`, `ev_f7708f62...`, `ev_1977fc67...`, `ev_8565277a...` | `inspect_native_exports` + `inspect_analysis_view` | Completa |
| **Uniones Metálicas I–V, Tubulares CIDECT y Modelo Analítico MEF** | `unionmet.dll` (896), `unmetcomp.dll` (794), `unionelems.dll` (1.088), `unionbase.dll` (2.107), `uniones.dll` (220), `placancl.dll` (81), `bimjsunion.dll` (75) | `ev_734f8a9a...`, `ev_8af125e1...`, `ev_9c3fae54...`, `ev_7dccd1f1...`, `ev_f2bbaf0f...`, `ev_19d27bf8...` | `inspect_native_exports` + `inspect_analysis_view` | Completa (5.261 funciones exportadas del subsistema de uniones) |
| **Cimentación, Interacción Terreno-Estructura, Ménsulas y Bielas-Tirantes 3D** | `elemcim.dll` (117), `zptipos.dll` (539), `eztipos.dll` (475), `mstipos.dll` (90), `terrepilot.dll` (28), `pilothorm.dll` (35), `strut3d.dll` (24) | `ev_86f3f346...`, `ev_a595da81...`, `ev_d5aa4807...`, `ev_e6d8c5b3...`, `ev_bcdf5340...`, `ev_fbff6cac...`, `ev_a94ab882...` | `inspect_native_exports` + `inspect_analysis_view` | Completa |
| **Solver No Lineal OpenSees, Láminas MEF Avanzadas y Dinámica** | `cyopensees.dll` (352), `frontlib.dll` (642), `calcmef.dll` (100), `calcmallad3d.dll` (51), `combsanl.dll` (190), `pushover.dll` (74) | `ev_74c425e9...`, `ev_e968ff62...`, `ev_6319c62a...`, `ev_0672309e...`, `ev_7e4dba5a...` | `inspect_native_exports` + `inspect_analysis_view` | Completa |
| **Documentación PDF Vectorial, BC3, DWG, SAP2000, BCF 2.1, Detalles y Ejemplos** | `pdf.dll` (66), `exportbc3.dll` (194), `cydwgdxf.dll` (28), `imporstr.dll` (28), `bsbcf.dll` (40), `cfgenvio.dll` (38), `ejemplos.dll` (15), `ejed3d.dll` (23), `det_*.dll` (19 DLLs) | `ev_a830be41...`, `ev_59740f80...`, `ev_6073aa33...`, `ev_8ab48a2a...`, `ev_fd06988e...`, `ev_6cb608cd...`, `ev_6658f68f...`, `ev_75d68e9c...` | `inspect_native_exports` + `inspect_analysis_view` | Completa |

---

## 2. Desglose Técnico de Capacidades del Original Comercial y Brechas Detectadas

### 2.1. Paños de Carga (`panyos3d.dll`), Láminas (`calcmef.dll`) y Cargas Superficiales
La decompilación de `panyos3d.dll` (`ev_ed127309...`, `ev_cee7e881...`, `ev_184e8b5d...`) y de `ed3mnucar.c` (`ed3dlib.dll`) demuestra que el flujo comercial incluye:
1. **Introducción geométrica y dirección de reparto (`nuevo_panyo`, `editar_panyo`, `seleccionar_direcc_panyo`)**:
   - Captura exacta al vértice inicial de cierre en coordenadas de pantalla (píxeles), cierre inmediato con clic derecho, `Enter` o doble clic, y paso final interactivo para señalar a qué arista/barra es paralela la **dirección de reparto unidireccional**.
   - Representación gráfica del paño mediante sombreado translúcido diferenciable de las láminas MEF y símbolo central con **flechas paralelas indicando la dirección de reparto**.
2. **Exclusión selectiva de barras interiores (`activar_desactivar_cargas_superf_barra`, `0x1805516d0`)**:
   - Permite marcar barras coplanares contenidas en el paño (p. ej., cruces de San Andrés, arriostramientos de cubierta o correas auxiliares) para que **no reciban reparto tributario** desde las cargas superficiales del paño.
3. **Descomposición exacta de cargas (`p3dcalsup_nousar_append_cargas_lineales_a_barras_panyo` y `p3dcalc_carga_lineal_equivalente`)**:
   - Soporta ámbitos: todo el paño (`p3dcarsup_append_uniforme_en_todo_el_panyo`), franjas en X o Y (`todo_x`, `todo_y`), y subpolígonos arbitrarios (`poligonal_uniforme`, `poligonal_variable`), con leyes uniformes o linealmente variables (`presion_inf`, `presion_sup`), bandas oblicuas (`p3dcalc_crea_puntos_banda_oblicua`) y transformación en tramos trapezoidales sobre las barras activas.
   - Incluye operaciones de `copiar_superficies_carga`, `mover_superficie_carga`, `dividir_panyo` y visualización 3D de prismas/vectores de presión/succión tanto en paños como en láminas (`CargaLamina3d`).

### 2.2. Acción Climática 3D: Viento, Efectos Orográficos, Nieve, Hielo y Base Municipal (`veviento.dll`, `compviento.dll`, `vientoorog.dll`, `ec1.dll`, `frnv.dll`, `asce.dll`, `pobesp.dll`)
En el original comercial, la acción climática **no se limita a naves del Generador de Pórticos**:
1. **Viento sobre paños de fachada/cubierta y por plantas (`veviento.dll`, `p3dcarsup_presiones_viento`, `compviento.dll`)**:
   - Cálculo automático de presiones exteriores $w_e = q_p(z_e) \cdot c_{pe}$ e interiores $w_i = q_p(z_i) \cdot c_{pi}$ sobre paños de cubierta (`p3dcarsup_puntos3d_en_panyo_cubierta`) y fachada (`p3dcarsup_puntos3d_en_panyo_fachada`) y sobre diafragmas de planta (`veviento_cargas_viento_en_planta`) con excentricidad accidental (`veviento_hay_excentricidad_para_carga_global_de_viento`).
   - Zonificación automática de bordes (`A, B, C, D, E` en paramentos verticales; `F, G, H, I, J` en cubiertas planas, a 1 agua, 2 aguas, 4 aguas, diente de sierra, marquesinas abiertas y bóvedas).
2. **Efecto topográfico / orográfico direccional (`vientoorog.dll`, 189 exports)**:
   - Configuración independiente en direcciones $+X, -X, +Y, -Y$ (`0°, 90°, 180°, 270°`) para **terreno llano, colina/loma 2D, colina 3D, escarpadura ascendente/descendente y valle**, calculando $c_o(z)$ (EC1 / CTE / NBR 6123) o $K_{zt}$ (ASCE 7 / CIRSOC 102 / Tailandia / India $k_3$).
3. **Normas internacionales de viento verificadas en `compviento.dll` (`ev_88977ad0...`)**:
   - `CTE DB SE-AE` (España), `Eurocódigo 1 EN 1991-1-4` (genérico + Anejos Nacionales de España, Portugal, Francia, Bélgica, Reino Unido, Italia, Polonia, Finlandia, Rumanía, Croacia, Eslovenia, Serbia, Luxemburgo, Chipre, Singapur, Malasia), `NV65` (`frnv.dll`, Francia), `ASCE/SEI 7-05 / 7-10 / 7-16 / 7-22` (`asce.dll`), `ABNT NBR 6123:1988 y 2023` (Brasil/Paraguay), `CIRSOC 102-2005 y 2025` (Argentina), `CFE 2020 / NTC 2017 / NTC 2023` (México), `NSR-10` (Colombia), `NCh432` (Chile), `IS 875` (India), `RNV 2013` (Argelia), `TS 498` (Turquía).
4. **Nieve, ventisqueros, hielo, lluvia y término municipal (`ec1.dll`, `asce.dll`, `pobesp.dll`)**:
   - Cargas de nieve con redistribución y acumulación local (ventisqueros en limahoyas, cubiertas adosadas a distinta cota y petos según `EN 1991-1-3`, `CTE DB SE-AE`, `NV65` y `ASCE 7 Cap. 7`), hielo atmosférico en celosías/torres (`ASCE 7 Cap. 10`) y selector de término municipal (`pobesp.dll`, `pobpor.dll`, `pobcol.dll`, `pobcan.dll`) con autocompletado de altitud y zonas climáticas.

### 2.3. Elementos Mixtos, Forjados Colaborantes/Joists y Secciones Genéricas (`forchapa.dll`, `vgmixta.dll`, `comppilmix.dll`, `viguejst.dll`, `secgenelelin.dll`)
Los `delay_imports` de `e3dcomun.dll` confirman la integración directa en CYPE 3D de:
1. **Forjados de chapa colaborante (`forchapa.dll`, 82 exports)**: `frcpanyo_*` con biblioteca de chapas grecadas, canto total, espesor de hormigón, solape, flecha en ejecución y necesidad de sopandas, armadura de positivos/negativos, rigidez equivalente y extrusión 3D (`frcpanyo_append_chapa_salida_3D`, `frcpanyo_append_hormigon_salida_3D`).
2. **Forjados de viguetas metálicas / *Steel Joists* (`viguejst.dll`, 42 exports)**: `vgjfor_*` y `vgjvta_*` con intereje, losa superior de compresión y viguetas/celosías de acero laminado o conformado.
3. **Vigas mixtas acero-hormigón (`vgmixta.dll`, 54 exports)**: `vgmixta_*` y `vgmperno_pernos_predefinidos` con anchos efectivos de losa colaborante ($b_{\text{eff}}$), comprobación de sección compuesta, momento último negativo y dimensionamiento de conectores de cortante (pernos Nelson) en zonas de momentos positivos y negativos.
4. **Pilares mixtos acero-hormigón (`comppilmix.dll`, 46 exports)**: comprobación y capacidad última $N-M_x-M_y$ según **Eurocódigo 4 (`cpmec4*`)** y **AISC 360 Cap. I (`cpmaisccomp_*`)** para perfiles I/H embebidos en hormigón rectangular/circular y perfiles tubulares circulares/rectangulares rellenos de hormigón (`CFST`), con conectores de rasante y acción sísmica.
5. **Secciones genéricas poligonales (`secgenelelin.dll`, 86 exports + `seccion.dll`, 1.414 exports)**: definición gráfica de cualquier contorno poligonal (con huecos interiores y simetrías) en hormigón armado (`sghormsgen_*` con barras longitudinales posicionadas libremente y cercos/ramas transversales), perfiles metálicos generales o materiales genéricos (`sgbibmatergen_*`), calculando propiedades torsionales/flexionales exactas.

### 2.4. Normativas Internacionales de Dimensionamiento (`aisc05.dll`, `aisc341comp.dll`, `aisigen.dll`, `acicomp.dll`, `cenudha*.dll`, `ndscomp.dll`, etc.)
Para alcanzar el 100% de fidelidad normativa sin aproximar normas americanas/internacionales con fórmulas europeas, cada familia debe ejecutar sus ecuaciones reglamentarias exactas:
1. **Acero laminado y armado**:
   - `CTE DB SE-A`, `EAE`, `Código Estructural CE-21`, `Eurocódigo 3 EN 1993-1-1` (+ Anejos Nacionales).
   - `ANSI/AISC 360-05 / 10 / 16 / 22` (**LRFD y ASD**, `aisc05.dll`) y `NTC-CDMX 2020 / 2023`.
   - `ANSI/AISC 341` diseño sismorresistente por capacidad para `SMF`, `IMF`, `OMF`, `SCBF`, `OCBF` y `EBF` con enlaces sísmicos (`aisc341comp.dll`).
   - `ABNT NBR 8800` (`nbr8800.dll`), `CSA S16` (`csa_s16_01.dll`), `BS 5950` (`british.dll`), `DIN 18800` (`din18800.dll`), `IS 800` (`is800.dll`), `CIRSOC 301` (`cirsoc.dll`), `NCh427` (`acchile.dll`), `SP 16.13330` (`rusia.dll`).
2. **Acero conformado en frío**:
   - `EN 1993-1-3` (`ec3genconf.dll`), `AISI S100` USA / México / Canadá `CSA S136` (`aisigen.dll`), `ABNT NBR 14762` (`nbr14762.dll`), `IS 801` (`is801.dll`).
3. **Hormigón armado, Nudos H.A. y Ménsulas cortas**:
   - `CE-21`, `EHE-08` (con Anejo 10 `ed3an10ehe`), `Eurocódigo 2 EN 1992-1-1` (`ec2comp.dll`).
   - `ACI 318-08 / 11 / 14 / 19 / 25` (`acicomp.dll`) y normas basadas en ACI (`CIRSOC 201`, `NSR-10`, `NCh430`, `NTE E.060`, `NB 1225001`, `NTC-CDMX`), `ABNT NBR 6118` (`nbrcomphorm.dll`), `BAEL 91` (`baelcomp.dll`), `BS 8110` (`bshcomp.dll`), `IS 456` (`ishcomp.dll`).
   - **Nudos viga-pilar H.A.** (`cenudhaec.dll`, `cenudhaaci.dll`, `cenudhacirsoc.dll`): confinamiento, cortante en nudo, biela diagonal y adherencia.
   - **Ménsulas cortas rectangulares y trapeciales** (`mstipos.dll`: `msrec_*`, `mstrap_*`, `tbmensu_*`), **huecos en vigas H.A.** (`chhueco`), **exposición ambiental y recubrimientos** (`ambiente.dll`, `calcrec.dll`, `aridohorm.dll`) y **fuego en H.A.** (`chdatincpil`).
4. **Madera y Aluminio**:
   - Madera: `CTE DB SE-M`, `Eurocódigo 5 EN 1995-1-1 + EN 1995-1-2 (Fuego)` (`ecgmad.dll`), `ANSI/AWC NDS + Fuego` (`ndscomp.dll`), `CIRSOC 601`, `ABNT NBR 7190` (`nbrmadera.dll`).
   - Aluminio: `Eurocódigo 9 EN 1999-1-1 + EN 1999-1-2 (Fuego)` (`eurocodigo9.dll`).

### 2.5. Uniones Metálicas I–V, Celosías Tubulares CIDECT y Análisis MEF Integrado (`unionmet.dll`, `unmetcomp.dll`, `unionelems.dll`)
El subsistema de uniones consta de tres capas completas:
1. **Catálogo completo de `unionmet.dll` (896 exports)**:
   - `umpivi001a..010a` y `umvipi002a..003a`: 10 familias de nudos pilar-viga y viga-pilar (soldadas y atornilladas con chapa frontal extendida/enrasada, al ala y al alma del pilar, esviadas, con cartelas inferiores/superiores, rigidizadores horizontales/inclinados/suplemento de alma, apoyo en cabeza de pilar o en hormigón).
   - `umbroc001a..002a`: brochales viga secundaria - viga principal (soldados, doble angular, chapa lateral *shear tab* con destajes superiores/inferiores).
   - `umemp001a..002b` y `umedemp2pz`: empalmes con cubrejuntas atornilladas de alas y alma, chapa frontal y soldadura a tope.
   - `umtub001a..008a` y `umpzcelosia`: 8 familias de nudos de celosías tubulares huecas **CIDECT** (`T`, `Y`, `X`, `K` con separación o solape, `N`, `KT`, multiplanares `TT`/`KK`) para `CHS`, `RHS`, `SHS` y cordón `IPE` con diagonales tubulares.
   - `umplc001`: placas de anclaje con rigidizadores pasantes/no pasantes, mortero de nivelación, llave de cortante (`shear lug`) y pernos rectos, en patilla o con placa circular.
2. **Motores normativos de `unmetcomp.dll` (794 exports)**:
   - `umeccomp` (EC3-1-8 / CTE / EAE), `umaisccomp` (AISC 360 Cap. J y K + AWS D1.1), `umaisccppre` (**AISC 358 uniones sísmicas precalificadas** `4E`, `4ES`, `8ES`, `RBS`), `umcsa1601gen` (CSA S16), `umnbrcomp` (NBR 8800) y `umis8002007` (IS 800).
3. **Edición libre de componentes (`unionelems.dll`, 1.088 exports) y Modelo Analítico MEF (`ed3obra_se_genera_modelo_analitico_uniones_mef`)**:
   - Edición individual de chapas (`unechapa`), biseles, huecos, recortes, cartelas (`unecartela`), angulares (`uneangular`), grupos y coordenadas individuales de tornillos/taladros (`unecjtorn`), arandelas (`unearandela`) y soldaduras a tope/ángulo; más resolución **MEF local elastoplástica ($J_2$, $\varepsilon_{pl} \le 5\%$)** de placas, contacto, tornillos y soldaduras (flujo CYPE Connect integrado).

### 2.6. Cimentación Completa, Interacción Terreno-Estructura y Bielas-Tirantes 3D (`elemcim.dll`, `zptipos.dll`, `eztipos.dll`, `terrepilot.dll`, `pilothorm.dll`, `strut3d.dll`)
1. **Interacción Terreno-Estructura (`elemcim.dll`)**: acoplamiento del módulo de balasto $k_s$ de zapatas (`elemcim_modulo_balasto_zapata`) y la rigidez axil de pilotes (`elemcim_rigidez_axil_pilotes_encepado`) con la matriz de rigidez global del solver (`elemcim_escribir_apoyo_encepado_en_front`).
2. **Todas las tipologías de zapatas (`zptipos.dll`, 539 exports)**: cuadradas/rectangulares de canto constante y **piramidales con pedestal** (`zpcuadpm`, `zprecpm`, `zmcuadpm`, `zmrecpm`), **combinadas de múltiples pilares** (`zpcomb`, `zpcomb2`) y **corridas lineales** (`zplin`, `zplin2`).
3. **Todas las tipologías de encepados (`eztipos.dll`, 475 exports) + `strut3d.dll`**: 1 pilote, 2, 3, 4, 5 (`ez5prect`), 6 (`ez6penta`), 7 (`ez7hexa`), malla rectangular $m \times n$ (`ezrec`), pentagonales, hexagonales, lineales múltiples (`ezlineal`) y *tubulões* brasileños, analizados con el motor espacial 3D de bielas y tirantes (`strut3d.dll`) en 8 normas (`EC2/CE-21`, `EHE-08`, `ACI 318`, `CIRSOC 201`, `NBR 6118`, `BS 8110`, `IS 456`, `SP 63`).
4. **Estratigrafía geotécnica y fuste de pilotes (`terrepilot.dll` + `pilothorm.dll`)**: columnas de estratos de terreno, hundimiento por punta + fuste, arrancamiento, rozamiento negativo, estabilidad lateral Winkler y tope estructural/armado del pilote y micropilote.

### 2.7. Solver No Lineal Avanzado (`cyopensees.dll`), Dinámica Sísmica (`sismo.dll`) y Herramientas 3D
1. **Elementos MEF avanzados (`cyopensees.dll`)**: láminas cuadriláteras de 4 nodos (`cyoscuad_crea`), triángulos cuadráticos de 6 nodos (`cyostriang6n`), sección de placa por fibras elastoplásticas $J_2$ (`PlateFiber_J2Plasticity`), malla de tetraedros (`Obra_GenerMallaTetraedros`) y acoplamiento interior barra-lámina (`cyoszonriglam`).
2. **No linealidad Corrotacional, rótulas $P-M_y-M_z$ y convergencia (`cyopensees.dll`)**: cinemática corrotacional de grandes desplazamientos (`cyopcnlgeo`), rótulas acopladas `cyosrpiamymz` y algoritmos Newton/Krylov-Newton/Broyden/Line-Search (`cyopcmejcnv`).
3. **Dinámica *Time-History* y controles sísmicos de edificio (`sismo.dll`)**: respuesta en el tiempo por acelerogramas, control de deriva entre plantas (`sislimdesp`), piso blando (`scoefpisobla`), torsión en planta y sobrerresistencia $\Omega_0$ (`sisesfcapsol`), además de cargas móviles de puente grúa (`puentegrua_datos`).

### 2.8. Informes PDF Vectoriales, Presupuesto BC3, DWG, SAP2000, BCF 2.1, Detalles y Ejemplos Oficiales
1. **PDF con gráficos vectoriales incrustados y esquema navegable (`pdf.dll`, `graficas.dll`)**: incrustación vectorial de diagramas de leyes, espectros, curvas Pushover, diagramas $N-M$, gráficas de armado de vigas, vistas 3D y despieces de cimentación/uniones dentro del PDF.
2. **Exportación e importación presupuestaria FIEBDC-3 `.bc3` (`exportbc3.dll`)**: generación completa de capítulos, partidas descompuestas, líneas de medición con GUID BIM y compatibilidad con Arquímedes / Generador de Precios.
3. **Interoperabilidad DWG real (`cydwgdxf.dll`), SAP2000 `.s2k` (`imporstr.dll`), BCF 2.1 (`bsbcf.dll`), OBJ/FBX y las 19 colecciones de detalles constructivos (`det_*.dll`)**.
4. **Las 14 Obras de Ejemplo oficiales (`ejed3d.dll`, `ejemplos.dll`) y gestión `.cyp` / `.bak` (`cfgenvio.dll`)**: acceso directo desde `Ejemplos` a las 14 estructuras reales de referencia, compresión/descompresión `.cyp` y copias de seguridad automáticas.
