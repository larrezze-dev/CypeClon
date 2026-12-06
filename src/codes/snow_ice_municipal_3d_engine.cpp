#include "codes/snow_ice_municipal_3d_engine.hpp"
#include "model/shells_panels_loads.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iomanip>
#include <numbers>
#include <sstream>
#include <unordered_set>

namespace cypeclon::codes {

namespace {

double lerp_clamped(double x, double x0, double x1, double y0, double y1) noexcept {
    if (std::abs(x1 - x0) < 1e-12) return y0;
    const double t = std::clamp((x - x0) / (x1 - x0), 0.0, 1.0);
    return y0 + t * (y1 - y0);
}

double poly_area_3d(const std::vector<core::Vec3d>& pts) noexcept {
    if (pts.size() < 3) return 0.0;
    core::Vec3d sum{0.0, 0.0, 0.0};
    const core::Vec3d& p0 = pts.front();
    for (std::size_t i = 1; i + 1 < pts.size(); ++i) {
        sum = sum + (pts[i] - p0).cross(pts[i + 1] - p0);
    }
    return 0.5 * sum.norm();
}

core::Vec3d poly_unit_normal_up(const std::vector<core::Vec3d>& pts) noexcept {
    if (pts.size() < 3) return {0.0, 0.0, 1.0};
    core::Vec3d sum{0.0, 0.0, 0.0};
    const core::Vec3d& p0 = pts.front();
    for (std::size_t i = 1; i + 1 < pts.size(); ++i) {
        sum = sum + (pts[i] - p0).cross(pts[i + 1] - p0);
    }
    if (sum.norm_sq() < 1e-16) return {0.0, 0.0, 1.0};
    core::Vec3d n = sum.normalized();
    if (n.z < 0.0) n = n * -1.0;
    return n;
}

core::Vec3d poly_centroid_area(const std::vector<core::Vec3d>& pts) noexcept {
    if (pts.empty()) return {0.0, 0.0, 0.0};
    if (pts.size() < 3) return pts.front();
    const core::Vec3d& p0 = pts.front();
    core::Vec3d wsum{0.0, 0.0, 0.0};
    double asum = 0.0;
    for (std::size_t i = 1; i + 1 < pts.size(); ++i) {
        const double a2 = (pts[i] - p0).cross(pts[i + 1] - p0).norm();
        if (a2 > 1e-14) {
            wsum = wsum + ((p0 + pts[i] + pts[i + 1]) * (1.0 / 3.0)) * a2;
            asum += a2;
        }
    }
    if (asum > 1e-12) return wsum * (1.0 / asum);
    return pts.front();
}

std::vector<core::Vec3d> clip_slab_3d(
    const std::vector<core::Vec3d>& poly,
    const core::Vec3d& origin,
    const core::Vec3d& dir,
    double a_min,
    double a_max
) {
    if (poly.size() < 3 || a_max <= a_min + 1e-6) return {};
    auto s1 = WindOrography3dEngine::recortar_poligono_semiespacio_3d(poly, origin, dir, a_min, false);
    if (s1.size() < 3) return {};
    return WindOrography3dEngine::recortar_poligono_semiespacio_3d(s1, origin, dir, a_max, true);
}

std::string to_lower_ascii(std::string_view sv) {
    std::string out(sv);
    for (char& ch : out) {
        if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
    }
    return out;
}

// Estima el diámetro/canto envolvente D_c (mm) de una barra a partir de su denominación de perfil
double estimar_diametro_envolvente_perfil_mm(std::string_view perfil) noexcept {
    double first_num = 0.0;
    std::size_t i = 0;
    while (i < perfil.size() && !(std::isdigit(static_cast<unsigned char>(perfil[i])))) {
        ++i;
    }
    if (i < perfil.size()) {
        try {
            first_num = std::stod(std::string(perfil.substr(i)));
        } catch (...) {
            first_num = 160.0;
        }
    }
    if (first_num < 12.0 || first_num > 1500.0) {
        return 160.0;
    }
    // Para perfiles en doble T (IPE/HEB/HEA/UPN), el perímetro expuesto equivale aproximadamente a 1.35 * h
    const std::string low = to_lower_ascii(perfil);
    if (low.find("ipe") != std::string::npos || low.find("heb") != std::string::npos ||
        low.find("hea") != std::string::npos || low.find("w") == 0) {
        return first_num * 1.25;
    }
    return first_num;
}

struct RoofSurfaceDesc {
    bool es_lamina{false};
    std::uint32_t id{0};
    std::vector<core::Vec3d> vertices;
    core::Vec3d normal_up{0.0, 0.0, 1.0};
    core::Vec3d centroid{0.0, 0.0, 0.0};
    core::BBox3d bbox{};
    double pitch_deg{0.0};
    double area_planta_m2{0.0};
    double z_min{0.0};
    double z_max{0.0};
};

} // namespace

std::string_view SnowIceMunicipal3dEngine::nombre_pais(PaisMapaClimatico pais) noexcept {
    switch (pais) {
        case PaisMapaClimatico::Espana:    return "España (CTE / pobesp.dll)";
        case PaisMapaClimatico::Portugal:  return "Portugal (EC1-AN / pobpor.dll)";
        case PaisMapaClimatico::Francia:   return "Francia (N84-EC1 / frnv.dll)";
        case PaisMapaClimatico::EEUU:      return "EE.UU. (ASCE 7-22 / asce.dll)";
        case PaisMapaClimatico::Argentina: return "Argentina (CIRSOC 104)";
        case PaisMapaClimatico::Colombia:  return "Colombia (NSR-10 / pobcol.dll)";
        case PaisMapaClimatico::Canada:    return "Canadá (NBCC / pobcan.dll)";
        case PaisMapaClimatico::Chile:     return "Chile (NCh431)";
        case PaisMapaClimatico::Mexico:    return "México (CFE / NTC)";
    }
    return "España (CTE / pobesp.dll)";
}

std::string_view SnowIceMunicipal3dEngine::nombre_norma(NormaNieveGlobal3d norma) noexcept {
    switch (norma) {
        case NormaNieveGlobal3d::CTE_DB_SE_AE_Espana:   return "CTE DB SE-AE Anejo E (España — Zonas 1..7)";
        case NormaNieveGlobal3d::EC1_EN1991_1_3_Europa: return "Eurocódigo 1 EN 1991-1-3 (Europa)";
        case NormaNieveGlobal3d::EC1_AN_Portugal_RSA:   return "EN 1991-1-3 AN Portugal (Zonas Z1..Z3)";
        case NormaNieveGlobal3d::NV65_N84_Francia:      return "Règles N84 / EN 1991-1-3 AN Francia (A1..E)";
        case NormaNieveGlobal3d::ASCE_7_22_USA:         return "ASCE/SEI 7-22 Cap. 7, 8 y 10 (Nieve, Lluvia y Hielo)";
        case NormaNieveGlobal3d::CIRSOC_104_Argentina:  return "CIRSOC 104 (Argentina)";
        case NormaNieveGlobal3d::NBCC_CSA_Canada:       return "NBCC / CSA S16 (Canadá — Ss + Sr)";
        case NormaNieveGlobal3d::NCh_431_Chile:         return "NCh431 (Chile)";
    }
    return "CTE DB SE-AE Anejo E (España)";
}

std::string_view SnowIceMunicipal3dEngine::nombre_exposicion(ExposicionNieveTejado exp) noexcept {
    switch (exp) {
        case ExposicionNieveTejado::BarridaPorViento: return "Barrida por el viento (Ce = 0.80)";
        case ExposicionNieveTejado::Normal:           return "Normal / Topografía estándar (Ce = 1.00)";
        case ExposicionNieveTejado::Resguardada:      return "Resguardada / Abrigada (Ce = 1.20)";
    }
    return "Normal (Ce = 1.00)";
}

std::string_view SnowIceMunicipal3dEngine::nombre_condicion_termica(CondicionTermicaCubierta ct) noexcept {
    switch (ct) {
        case CondicionTermicaCubierta::AisladaCalefactadaNormal: return "Aislada / Calefactada estándar (Ct = 1.00)";
        case CondicionTermicaCubierta::NoCalefactadaFria:        return "No calefactada / ventilada fría (Ct = 1.10 ASCE / 1.0 EC1)";
        case CondicionTermicaCubierta::CongeladorInvernaderoFrio:return "Cámara frigorífica / congelación (Ct = 1.20)";
        case CondicionTermicaCubierta::AcristaladaConFuerteFusion:return "Acristalada con fusión térmica verificada (Ct = 0.85)";
    }
    return "Normal (Ct = 1.00)";
}

const std::vector<RegistroTerminoMunicipal>& SnowIceMunicipal3dEngine::catalogo_municipios() {
    static const std::vector<RegistroTerminoMunicipal> kCatalogo = {
        // --- ESPAÑA (`pobesp.dll` + `stgezesp_zonas_espanya` / `stgezesp_zonas_canarias`) ---
        {PaisMapaClimatico::Espana, "Comunidad de Madrid", "Madrid", "Madrid", true, 655.0, 4, "Zona 4", "A", 26.0, 0.60, 0.04, 90.0, 6.0},
        {PaisMapaClimatico::Espana, "Comunidad de Madrid", "Madrid", "Navacerrada", false, 1203.0, 1, "Zona 1", "B", 27.0, 2.20, 0.04, 105.0, 18.0},
        {PaisMapaClimatico::Espana, "Comunidad de Madrid", "Madrid", "Alcalá de Henares", false, 588.0, 4, "Zona 4", "A", 26.0, 0.60, 0.04, 85.0, 4.0},
        {PaisMapaClimatico::Espana, "Cataluña", "Barcelona", "Barcelona", true, 12.0, 5, "Zona 5", "C", 29.0, 0.40, 0.04, 135.0, 0.0},
        {PaisMapaClimatico::Espana, "Cataluña", "Girona", "Puigcerdà", false, 1202.0, 2, "Zona 2", "B", 27.0, 2.90, 0.09, 120.0, 20.0},
        {PaisMapaClimatico::Espana, "Cataluña", "Lleida", "Vielha e Mijaran", false, 974.0, 2, "Zona 2", "B", 27.0, 2.00, 0.10, 115.0, 22.0},
        {PaisMapaClimatico::Espana, "País Vasco", "Bizkaia", "Bilbao", true, 19.0, 3, "Zona 3", "C", 29.0, 0.30, 0.04, 125.0, 0.0},
        {PaisMapaClimatico::Espana, "País Vasco", "Álava", "Vitoria-Gasteiz", true, 525.0, 1, "Zona 1", "B", 27.0, 0.70, 0.04, 95.0, 8.0},
        {PaisMapaClimatico::Espana, "Aragón", "Zaragoza", "Zaragoza", true, 200.0, 4, "Zona 4", "B", 27.0, 0.30, 0.04, 85.0, 4.0},
        {PaisMapaClimatico::Espana, "Aragón", "Huesca", "Jaca", false, 820.0, 2, "Zona 2", "B", 27.0, 1.45, 0.08, 110.0, 16.0},
        {PaisMapaClimatico::Espana, "Aragón", "Teruel", "Teruel", true, 915.0, 2, "Zona 2", "A", 26.0, 1.75, 0.04, 90.0, 12.0},
        {PaisMapaClimatico::Espana, "Castilla y León", "León", "León", true, 838.0, 1, "Zona 1", "A", 26.0, 1.20, 0.04, 85.0, 12.0},
        {PaisMapaClimatico::Espana, "Castilla y León", "Burgos", "Burgos", true, 856.0, 1, "Zona 1", "A", 26.0, 1.25, 0.04, 85.0, 12.0},
        {PaisMapaClimatico::Espana, "Castilla y León", "Soria", "Soria", true, 1063.0, 1, "Zona 1", "A", 26.0, 1.70, 0.04, 85.0, 15.0},
        {PaisMapaClimatico::Espana, "Castilla y León", "Ávila", "Ávila", true, 1131.0, 1, "Zona 1", "A", 26.0, 1.90, 0.04, 85.0, 15.0},
        {PaisMapaClimatico::Espana, "Comunitat Valenciana", "Valencia", "València", true, 15.0, 5, "Zona 5", "B", 27.0, 0.20, 0.06, 150.0, 0.0},
        {PaisMapaClimatico::Espana, "Andalucía", "Sevilla", "Sevilla", true, 11.0, 6, "Zona 6", "B", 27.0, 0.20, 0.07, 105.0, 0.0},
        {PaisMapaClimatico::Espana, "Andalucía", "Granada", "Granada", true, 684.0, 6, "Zona 6", "A", 26.0, 0.55, 0.24, 90.0, 6.0},
        {PaisMapaClimatico::Espana, "Andalucía", "Granada", "Monachil (Sierra Nevada)", false, 2100.0, 6, "Zona 6", "C", 29.0, 4.10, 0.23, 110.0, 25.0},
        {PaisMapaClimatico::Espana, "Galicia", "A Coruña", "Santiago de Compostela", false, 260.0, 3, "Zona 3", "C", 29.0, 0.40, 0.04, 130.0, 0.0},
        {PaisMapaClimatico::Espana, "Principado de Asturias", "Asturias", "Oviedo", true, 232.0, 1, "Zona 1", "B", 27.0, 0.45, 0.04, 115.0, 4.0},
        {PaisMapaClimatico::Espana, "Canarias", "Las Palmas", "Las Palmas de Gran Canaria", true, 8.0, 7, "Zona 7", "C", 29.0, 0.00, 0.04, 110.0, 0.0},
        {PaisMapaClimatico::Espana, "Canarias", "Santa Cruz de Tenerife", "La Orotava (Teide)", false, 1500.0, 7, "Zona 7", "C", 29.0, 0.55, 0.04, 115.0, 8.0},

        // --- PORTUGAL (`pobpor.dll` + `stgezesp_zonas_portugal`) ---
        {PaisMapaClimatico::Portugal, "Área Metropolitana de Lisboa", "Lisboa", "Lisboa", true, 45.0, 3, "Z3", "B", 30.0, 0.10, 0.17, 110.0, 0.0},
        {PaisMapaClimatico::Portugal, "Norte", "Porto", "Porto", true, 85.0, 2, "Z2", "B", 30.0, 0.20, 0.08, 125.0, 0.0},
        {PaisMapaClimatico::Portugal, "Centro", "Guarda", "Guarda", true, 1056.0, 1, "Z1", "A", 27.0, 1.65, 0.08, 105.0, 16.0},
        {PaisMapaClimatico::Portugal, "Centro", "Castelo Branco", "Covilhã (Serra da Estrela)", false, 1200.0, 1, "Z1", "B", 30.0, 2.15, 0.10, 115.0, 20.0},

        // --- FRANCIA (`frnv.dll` + `stgezesp_zonas_francia`) ---
        {PaisMapaClimatico::Francia, "Île-de-France", "Paris", "Paris", true, 35.0, 1, "A1", "2", 24.0, 0.45, 0.04, 95.0, 6.0},
        {PaisMapaClimatico::Francia, "Auvergne-Rhône-Alpes", "Rhône", "Lyon", true, 175.0, 2, "A2", "2", 24.0, 0.45, 0.07, 105.0, 8.0},
        {PaisMapaClimatico::Francia, "Auvergne-Rhône-Alpes", "Haute-Savoie", "Chamonix-Mont-Blanc", false, 1035.0, 5, "E", "2", 24.0, 3.85, 0.16, 120.0, 25.0},
        {PaisMapaClimatico::Francia, "Provence-Alpes-Côte d'Azur", "Bouches-du-Rhône", "Marseille", true, 12.0, 2, "A2", "3", 26.0, 0.45, 0.08, 130.0, 0.0},

        // --- EE.UU. (`asce.dll` + `stgezesp_zonas_eeuu`) ---
        {PaisMapaClimatico::EEUU, "Northeast", "New York", "New York City", false, 10.0, 3, "pg=1.20", "Exp C", 51.0, 1.20, 0.11, 110.0, 19.0},
        {PaisMapaClimatico::EEUU, "Midwest", "Illinois", "Chicago", false, 181.0, 4, "pg=1.44", "Exp C", 47.0, 1.44, 0.06, 105.0, 19.0},
        {PaisMapaClimatico::EEUU, "Mountain", "Colorado", "Denver", true, 1609.0, 5, "pg=1.68", "Exp C", 51.0, 1.68, 0.09, 85.0, 13.0},
        {PaisMapaClimatico::EEUU, "Alaska", "Anchorage", "Anchorage", false, 31.0, 6, "pg=2.65", "Exp C", 54.0, 2.65, 0.45, 75.0, 25.0},
        {PaisMapaClimatico::EEUU, "Southeast", "Florida", "Miami", false, 2.0, 1, "pg=0.00", "Exp D", 76.0, 0.00, 0.03, 180.0, 0.0},

        // --- ARGENTINA (`CIRSOC 104 / 102` + `stgezesp_zonas_argentina`) ---
        {PaisMapaClimatico::Argentina, "Región Pampeana", "Buenos Aires", "Ciudad Autónoma de Buenos Aires", true, 25.0, 1, "Sin nieve", "B", 45.0, 0.00, 0.04, 130.0, 0.0},
        {PaisMapaClimatico::Argentina, "Cuyo", "Mendoza", "Mendoza", true, 746.0, 2, "Zona II", "B", 44.0, 0.60, 0.35, 80.0, 8.0},
        {PaisMapaClimatico::Argentina, "Patagonia", "Río Negro", "San Carlos de Bariloche", false, 893.0, 5, "Zona Andina", "C", 52.0, 2.80, 0.25, 110.0, 20.0},

        // --- COLOMBIA (`pobcol.dll` + `stgezesp_zonas_colombia`) ---
        {PaisMapaClimatico::Colombia, "Región Andina", "Cundinamarca", "Bogotá D.C.", true, 2640.0, 1, "Granizo", "B", 28.0, 0.50, 0.15, 140.0, 0.0},
        {PaisMapaClimatico::Colombia, "Región Andina", "Antioquia", "Medellín", true, 1495.0, 1, "Granizo", "B", 28.0, 0.40, 0.15, 145.0, 0.0},

        // --- CANADÁ (`pobcan.dll`) ---
        {PaisMapaClimatico::Canada, "Quebec", "Quebec", "Montréal", false, 36.0, 5, "Ss=2.6+Sr=0.4", "Exp B", 29.0, 2.60, 0.14, 95.0, 25.0},
        {PaisMapaClimatico::Canada, "Ontario", "Ontario", "Toronto", true, 76.0, 3, "Ss=1.1+Sr=0.4", "Exp B", 28.0, 1.10, 0.08, 95.0, 20.0},

        // --- CHILE (`NCh431` + `stgezesp_zonas_chile`) ---
        {PaisMapaClimatico::Chile, "Zona Central", "Región Metropolitana", "Santiago", true, 570.0, 2, "Lat 33°S", "U", 30.0, 0.25, 0.30, 85.0, 4.0},
        {PaisMapaClimatico::Chile, "Zona Austral", "Magallanes", "Punta Arenas", true, 34.0, 5, "Lat 53°S", "W", 45.0, 1.50, 0.20, 90.0, 16.0},

        // --- MÉXICO (`CFE / NTC` + `stgezesp_zonas_mexico`) ---
        {PaisMapaClimatico::Mexico, "Valle de México", "Ciudad de México", "Ciudad de México", true, 2240.0, 1, "Granizo NTC", "B", 31.0, 0.35, 0.26, 120.0, 0.0},
        {PaisMapaClimatico::Mexico, "Estado de México", "Estado de México", "Toluca de Lerdo", true, 2660.0, 2, "Alta montaña", "B", 30.0, 0.65, 0.18, 110.0, 6.0}
    };
    return kCatalogo;
}

std::vector<std::string> SnowIceMunicipal3dEngine::listar_provincias(PaisMapaClimatico pais) {
    std::vector<std::string> provs;
    for (const auto& m : catalogo_municipios()) {
        if (m.pais == pais &&
            std::find(provs.begin(), provs.end(), m.provincia_o_departamento) == provs.end()) {
            provs.push_back(m.provincia_o_departamento);
        }
    }
    return provs;
}

std::vector<RegistroTerminoMunicipal> SnowIceMunicipal3dEngine::listar_municipios_provincia(
    PaisMapaClimatico pais,
    std::string_view provincia
) {
    std::vector<RegistroTerminoMunicipal> out;
    for (const auto& m : catalogo_municipios()) {
        if (m.pais == pais && (provincia.empty() || m.provincia_o_departamento == provincia)) {
            out.push_back(m);
        }
    }
    return out;
}

std::optional<RegistroTerminoMunicipal> SnowIceMunicipal3dEngine::buscar_municipio(
    PaisMapaClimatico pais,
    std::string_view nombre_municipio
) {
    const std::string needle = to_lower_ascii(nombre_municipio);
    if (needle.empty()) return std::nullopt;
    for (const auto& m : catalogo_municipios()) {
        if (m.pais == pais && to_lower_ascii(m.municipio) == needle) {
            return m;
        }
    }
    for (const auto& m : catalogo_municipios()) {
        if (m.pais == pais && to_lower_ascii(m.municipio).find(needle) != std::string::npos) {
            return m;
        }
    }
    return std::nullopt;
}

bool SnowIceMunicipal3dEngine::aplicar_municipio_a_configuracion(
    const RegistroTerminoMunicipal& mun,
    ConfiguracionNieveHieloGlobal3d& cfg_nieve,
    ConfiguracionVientoGlobal3d* cfg_viento_opt,
    model::Obra* obra_opt
) {
    cfg_nieve.pais = mun.pais;
    cfg_nieve.provincia_seleccionada = mun.provincia_o_departamento;
    cfg_nieve.municipio_seleccionado = mun.municipio;
    cfg_nieve.zona_climatica_nieve = mun.zona_climatica_nieve;
    cfg_nieve.altitud_emplazamiento_m = mun.altitud_m;
    cfg_nieve.intensidad_pluviometrica_mm_h = mun.intensidad_pluviometrica_mm_h;

    if (mun.espesor_hielo_base_t0_mm > 0.0) {
        cfg_nieve.espesor_radial_hielo_t0_mm = mun.espesor_hielo_base_t0_mm;
    }

    switch (mun.pais) {
        case PaisMapaClimatico::Espana:
            cfg_nieve.norma = NormaNieveGlobal3d::CTE_DB_SE_AE_Espana;
            cfg_nieve.usar_sk_usuario_manual = false;
            break;
        case PaisMapaClimatico::Portugal:
            cfg_nieve.norma = NormaNieveGlobal3d::EC1_AN_Portugal_RSA;
            cfg_nieve.usar_sk_usuario_manual = false;
            break;
        case PaisMapaClimatico::Francia:
            cfg_nieve.norma = NormaNieveGlobal3d::NV65_N84_Francia;
            cfg_nieve.usar_sk_usuario_manual = false;
            break;
        case PaisMapaClimatico::EEUU:
            cfg_nieve.norma = NormaNieveGlobal3d::ASCE_7_22_USA;
            cfg_nieve.usar_sk_usuario_manual = true;
            cfg_nieve.sk_manual_kn_m2 = mun.carga_nieve_referencia_kn_m2;
            break;
        case PaisMapaClimatico::Argentina:
            cfg_nieve.norma = NormaNieveGlobal3d::CIRSOC_104_Argentina;
            cfg_nieve.usar_sk_usuario_manual = true;
            cfg_nieve.sk_manual_kn_m2 = mun.carga_nieve_referencia_kn_m2;
            break;
        case PaisMapaClimatico::Canada:
            cfg_nieve.norma = NormaNieveGlobal3d::NBCC_CSA_Canada;
            cfg_nieve.usar_sk_usuario_manual = true;
            cfg_nieve.sk_manual_kn_m2 = mun.carga_nieve_referencia_kn_m2;
            break;
        case PaisMapaClimatico::Chile:
            cfg_nieve.norma = NormaNieveGlobal3d::NCh_431_Chile;
            cfg_nieve.usar_sk_usuario_manual = false;
            break;
        default:
            cfg_nieve.norma = NormaNieveGlobal3d::EC1_EN1991_1_3_Europa;
            cfg_nieve.usar_sk_usuario_manual = true;
            cfg_nieve.sk_manual_kn_m2 = mun.carga_nieve_referencia_kn_m2;
            break;
    }

    if (cfg_nieve.sincronizar_viento_y_sismo_obra) {
        if (cfg_viento_opt != nullptr) {
            cfg_viento_opt->velocidad_basica_vb_m_s = mun.velocidad_viento_vb_m_s;
            if (mun.pais == PaisMapaClimatico::Espana) cfg_viento_opt->norma = NormaVientoGlobal3d::CTE_DB_SE_AE_Espana;
            else if (mun.pais == PaisMapaClimatico::Portugal) cfg_viento_opt->norma = NormaVientoGlobal3d::EC1_AN_Espana_Portugal_Italia;
            else if (mun.pais == PaisMapaClimatico::Francia) cfg_viento_opt->norma = NormaVientoGlobal3d::NV65_Francia;
            else if (mun.pais == PaisMapaClimatico::EEUU) cfg_viento_opt->norma = NormaVientoGlobal3d::ASCE_7_22_USA;
            else if (mun.pais == PaisMapaClimatico::Argentina) cfg_viento_opt->norma = NormaVientoGlobal3d::CIRSOC_102_2025;
            else if (mun.pais == PaisMapaClimatico::Colombia) cfg_viento_opt->norma = NormaVientoGlobal3d::NSR_10_Colombia;
            else if (mun.pais == PaisMapaClimatico::Chile) cfg_viento_opt->norma = NormaVientoGlobal3d::NCh_432_Chile;
            else if (mun.pais == PaisMapaClimatico::Mexico) cfg_viento_opt->norma = NormaVientoGlobal3d::CFE_2020_NTC_CDMX_2023;
        }
        if (obra_opt != nullptr) {
            obra_opt->datos_generales_mut().aceleracion_sismica_basica_g = mun.aceleracion_sismica_ab_g;
        }
    }
    return true;
}

double SnowIceMunicipal3dEngine::calcular_sk_terreno_kn_m2(const ConfiguracionNieveHieloGlobal3d& cfg) noexcept {
    if (cfg.usar_sk_usuario_manual) {
        return std::max(0.0, cfg.sk_manual_kn_m2);
    }

    const double A = std::max(0.0, cfg.altitud_emplazamiento_m);
    const int z = std::clamp<int>(cfg.zona_climatica_nieve, 1, 7);

    switch (cfg.norma) {
        case NormaNieveGlobal3d::CTE_DB_SE_AE_Espana: {
            // CTE DB SE-AE Anejo E Tabla E.2 (Zonas 1..7, cotas 0, 200, 400, 500, 600, 700, 800, 900, 1000, 1200, 1400, 1600 m)
            if (z == 7) {
                // Islas Canarias: 0 hasta 1000 m, incremento gradual en cumbres (Teide / Roque de los Muchachos)
                if (A <= 1000.0) return 0.0;
                return 0.20 + 0.85 * std::pow((A - 1000.0) / 1000.0, 1.5);
            }
            static constexpr double kAlt[8] = {0.0, 200.0, 400.0, 600.0, 800.0, 1000.0, 1200.0, 1600.0};
            static constexpr double kTablaE2[6][8] = {
                {0.30, 0.50, 0.60, 0.90, 1.20, 1.70, 2.30, 4.00}, // Zona 1 (Cantábrica / Meseta Norte)
                {0.40, 0.50, 0.60, 0.90, 1.30, 2.00, 2.90, 5.20}, // Zona 2 (Pirineos / Ibérica Norte)
                {0.20, 0.20, 0.30, 0.50, 0.80, 1.20, 1.90, 3.50}, // Zona 3 (Galicia / Costa Atlántica)
                {0.20, 0.20, 0.40, 0.60, 0.90, 1.40, 2.20, 4.00}, // Zona 4 (Meseta Central / Valle Ebro)
                {0.20, 0.20, 0.30, 0.40, 0.70, 1.10, 1.70, 3.10}, // Zona 5 (Litoral Mediterráneo Norte)
                {0.20, 0.20, 0.20, 0.40, 0.70, 1.20, 1.90, 3.60}  // Zona 6 (Sur Peninsular / Béticas)
            };
            const double* row = kTablaE2[z - 1];
            if (A <= kAlt[0]) return row[0];
            for (int k = 0; k < 7; ++k) {
                if (A <= kAlt[k + 1]) {
                    return lerp_clamped(A, kAlt[k], kAlt[k + 1], row[k], row[k + 1]);
                }
            }
            // Extrapolación cuadrática reglamentaria por encima de 1600 m (EN 1991-1-3 Anexo C Ibérica)
            return row[7] * std::pow(1.0 + (A - 1600.0) / 900.0, 2.0);
        }

        case NormaNieveGlobal3d::EC1_AN_Portugal_RSA: {
            // EN 1991-1-3 AN Portugal: C_1 + C_2 * (A / 100)^2 (Z1=0.30, Z2=0.20, Z3=0.10)
            const double C1 = (z == 1) ? 0.30 : ((z == 2) ? 0.20 : 0.10);
            const double C2 = (z == 1) ? 0.012 : ((z == 2) ? 0.010 : 0.006);
            return C1 + C2 * (A / 100.0) * (A / 100.0);
        }

        case NormaNieveGlobal3d::NV65_N84_Francia: {
            // Règles N84 / EN 1991-1-3 AN Francia: s_0,k (A1=0.45, A2=0.45, B1=0.55, C1=0.65, D=0.90, E=1.40) + Δs_1(A)
            static constexpr double kS0Fr[7] = {0.45, 0.45, 0.55, 0.65, 0.90, 1.40, 1.80};
            const double s0 = kS0Fr[z - 1];
            double ds = 0.0;
            if (A > 200.0 && A <= 500.0) {
                ds = (z >= 5 ? 0.0015 : 0.0010) * (A - 200.0);
            } else if (A > 500.0 && A <= 1000.0) {
                ds = (z >= 5 ? 0.45 : 0.30) + (z >= 5 ? 0.0035 : 0.0025) * (A - 500.0);
            } else if (A > 1000.0) {
                ds = (z >= 5 ? 2.20 : 1.55) + 0.0070 * (A - 1000.0);
            }
            return s0 + ds;
        }

        case NormaNieveGlobal3d::EC1_EN1991_1_3_Europa: {
            // EN 1991-1-3 Anexo C (Región Ibérica / Central Europea)
            const double Znum = static_cast<double>(z);
            return std::max(0.20, (0.42 * Znum - 0.10) * (1.0 + std::pow(A / 520.0, 2.0)));
        }

        case NormaNieveGlobal3d::ASCE_7_22_USA:
        case NormaNieveGlobal3d::CIRSOC_104_Argentina:
        case NormaNieveGlobal3d::NBCC_CSA_Canada:
        case NormaNieveGlobal3d::NCh_431_Chile: {
            const double base_z = 0.35 * static_cast<double>(z);
            return base_z * (1.0 + std::pow(std::max(0.0, A - 300.0) / 800.0, 1.6));
        }
    }
    return 0.60;
}

double SnowIceMunicipal3dEngine::obtener_ce_exposicion(
    NormaNieveGlobal3d norma,
    ExposicionNieveTejado exp
) noexcept {
    if (norma == NormaNieveGlobal3d::ASCE_7_22_USA || norma == NormaNieveGlobal3d::CIRSOC_104_Argentina) {
        switch (exp) {
            case ExposicionNieveTejado::BarridaPorViento: return 0.90;
            case ExposicionNieveTejado::Normal:           return 1.00;
            case ExposicionNieveTejado::Resguardada:      return 1.20;
        }
    }
    switch (exp) {
        case ExposicionNieveTejado::BarridaPorViento: return 0.80;
        case ExposicionNieveTejado::Normal:           return 1.00;
        case ExposicionNieveTejado::Resguardada:      return 1.20;
    }
    return 1.00;
}

double SnowIceMunicipal3dEngine::obtener_ct_termico(
    NormaNieveGlobal3d norma,
    CondicionTermicaCubierta ct
) noexcept {
    switch (ct) {
        case CondicionTermicaCubierta::AisladaCalefactadaNormal:
            return 1.00;
        case CondicionTermicaCubierta::NoCalefactadaFria:
            return (norma == NormaNieveGlobal3d::ASCE_7_22_USA ||
                    norma == NormaNieveGlobal3d::CIRSOC_104_Argentina)
                       ? 1.10
                       : 1.00;
        case CondicionTermicaCubierta::CongeladorInvernaderoFrio:
            return 1.20;
        case CondicionTermicaCubierta::AcristaladaConFuerteFusion:
            return 0.85;
    }
    return 1.00;
}

double SnowIceMunicipal3dEngine::calcular_coeficiente_forma_mu1(
    const ConfiguracionNieveHieloGlobal3d& cfg,
    double angulo_faldon_deg
) noexcept {
    const double alpha = std::clamp(angulo_faldon_deg, 0.0, 85.0);

    if (cfg.impedimento_deslizamiento_faldones) {
        // EN 1991-1-3 §5.2(3)b / CTE DB SE-AE §3.5.3: con barreras retienenieve no se reduce por deslizamiento (μ1 >= 0.80)
        return (cfg.norma == NormaNieveGlobal3d::ASCE_7_22_USA ||
                cfg.norma == NormaNieveGlobal3d::CIRSOC_104_Argentina)
                   ? 1.00
                   : 0.80;
    }

    if (cfg.norma == NormaNieveGlobal3d::ASCE_7_22_USA ||
        cfg.norma == NormaNieveGlobal3d::CIRSOC_104_Argentina) {
        // ASCE 7-22 Fig. 7.4-1: factor de pendiente C_s sobre p_f = 0.7 * C_e * C_t * I_s * p_g
        const double alpha_start = (cfg.condicion_termica == CondicionTermicaCubierta::NoCalefactadaFria) ? 37.5 : 30.0;
        if (alpha <= alpha_start) return 1.00;
        if (alpha >= 70.0) return 0.0;
        return (70.0 - alpha) / (70.0 - alpha_start);
    }

    // EN 1991-1-3 Tabla 5.2 / CTE DB SE-AE Tabla 3.7 / Règles N84:
    //   0° <= α <= 30° : μ_1 = 0.80
    //  30° <  α <  60° : μ_1 = 0.80 * (60 - α) / 30
    //         α >= 60° : μ_1 = 0.0
    if (alpha <= 30.0) return 0.80;
    if (alpha >= 60.0) return 0.0;
    return 0.80 * (60.0 - alpha) / 30.0;
}

double SnowIceMunicipal3dEngine::calcular_coeficiente_limahoya_mu2(double angulo_medio_deg) noexcept {
    // EN 1991-1-3 Tabla 5.2:
    //   0° <= ᾱ <= 30° : μ_2 = 0.80 + 0.80 * ᾱ / 30
    //  30° <  ᾱ <  60° : μ_2 = 1.60
    const double a = std::clamp(angulo_medio_deg, 0.0, 60.0);
    if (a <= 30.0) {
        return 0.80 + 0.80 * (a / 30.0);
    }
    return 1.60;
}

CargaLinealHieloAlero3d SnowIceMunicipal3dEngine::evaluar_manguito_hielo_barra(
    const ConfiguracionNieveHieloGlobal3d& cfg,
    const model::Barra3d& barra,
    double z_media_barra_m
) {
    CargaLinealHieloAlero3d out{};
    out.barra_id = barra.id;
    out.codigo_hipotesis = "H_Hielo";
    out.concepto = "Manguito radial de hielo atmosférico (ASCE 7 Cap. 10 / ISO 12494)";

    const double z_rel = std::max(3.0, z_media_barra_m - cfg.cota_rasante_suelo_z0_m);
    const double kz_ice = std::min(1.40, std::pow(z_rel / 10.0, 0.10));
    const double ii = std::clamp(cfg.factor_importancia_is, 0.80, 1.25);
    // ASCE 7-22 Ec. 10.4-5: t_d = 2.0 * t * I_i * f_z * K_zt^0.35 (aquí t_0 ya es espesor base nominal 50 años -> factor f_z)
    const double td_mm = std::max(0.0, cfg.espesor_radial_hielo_t0_mm * ii * kz_ice);
    const double dc_mm = estimar_diametro_envolvente_perfil_mm(barra.perfil);

    const double td_m = td_mm * 1.0e-3;
    const double dc_m = dc_mm * 1.0e-3;
    // Área transversal del cilindro anular de hielo A_i = π * t_d * (D_c + t_d) (ASCE 7 Ec. 10.4-2)
    const double area_hielo_m2 = std::numbers::pi * td_m * (dc_m + td_m);
    const double q_kn_m = area_hielo_m2 * std::max(5.0, cfg.peso_especifico_hielo_kn_m3);

    out.espesor_hielo_td_mm = td_mm;
    out.diametro_envolvente_dc_mm = dc_mm;
    out.ancho_expuesto_incrementado_mm = dc_mm + 2.0 * td_mm;
    out.q_vertical_kn_m = q_kn_m;
    return out;
}

double SnowIceMunicipal3dEngine::calcular_sobrecarga_lluvia_kn_m2(
    const ConfiguracionNieveHieloGlobal3d& cfg
) noexcept {
    // ASCE 7-22 §8.3 Ec. 8.3-1: R = 0.0098 * (d_s + d_h) (kN/m²), donde d_h depende del caudal sobre rebosadero Q y la isoyeta i (mm/h)
    const double ds_mm = std::max(0.0, cfg.altura_imbornal_emergencia_ds_mm);
    const double dh_mm = 0.32 * std::max(0.0, cfg.intensidad_pluviometrica_mm_h); // Lámina hidráulica sobre aliviadero
    return 0.00980665 * (ds_mm + dh_mm);
}

ResumenGeneracionNieveHielo3d SnowIceMunicipal3dEngine::calcular_previsualizacion(
    const model::Obra& obra,
    const ConfiguracionNieveHieloGlobal3d& cfg
) {
    ResumenGeneracionNieveHielo3d res{};
    res.sk_terreno_kn_m2 = calcular_sk_terreno_kn_m2(cfg);
    res.ce_exposicion = obtener_ce_exposicion(cfg.norma, cfg.exposicion);
    res.ct_termico = obtener_ct_termico(cfg.norma, cfg.condicion_termica);
    res.q_lluvia_embalsamiento_kn_m2 = calcular_sobrecarga_lluvia_kn_m2(cfg);

    const bool is_asce_family = (cfg.norma == NormaNieveGlobal3d::ASCE_7_22_USA ||
                                 cfg.norma == NormaNieveGlobal3d::CIRSOC_104_Argentina);
    const double base_factor = is_asce_family
                                   ? (0.70 * res.ce_exposicion * res.ct_termico * cfg.factor_importancia_is)
                                   : (res.ce_exposicion * res.ct_termico * cfg.factor_importancia_is);

    // Sobrecarga de lluvia sobre nieve (ASCE 7-22 §7.10 `asce_carga_nieve_base_con_sobrecarga_por_lluvia` / NBCC S_r)
    if (cfg.norma == NormaNieveGlobal3d::ASCE_7_22_USA &&
        res.sk_terreno_kn_m2 > 0.05 && res.sk_terreno_kn_m2 <= 0.96) {
        res.sobrecarga_lluvia_sobre_nieve_kn_m2 = 0.24;
    } else if (cfg.norma == NormaNieveGlobal3d::NBCC_CSA_Canada && res.sk_terreno_kn_m2 > 0.05) {
        res.sobrecarga_lluvia_sobre_nieve_kn_m2 = 0.40;
    }

    // 1. Recopilar todas las superficies de cubierta (Paños y Láminas con |n_z| >= sin 20°, es decir pendiente <= 70°)
    std::vector<RoofSurfaceDesc> roofs;
    auto push_if_roof = [&](bool es_lam, std::uint32_t id, const std::vector<core::Vec3d>& verts) {
        if (verts.size() < 3) return;
        const core::Vec3d n_up = poly_unit_normal_up(verts);
        if (n_up.z < std::sin(20.0 * std::numbers::pi / 180.0)) {
            return; // Es paramento vertical/fachada, no recibe nieve superficial
        }
        RoofSurfaceDesc r{};
        r.es_lamina = es_lam;
        r.id = id;
        r.vertices = verts;
        r.normal_up = n_up;
        r.centroid = poly_centroid_area(verts);
        r.pitch_deg = std::acos(std::clamp(n_up.z, -1.0, 1.0)) * (180.0 / std::numbers::pi);
        r.area_planta_m2 = poly_area_3d(verts) * n_up.z;
        r.z_min = 1e9;
        r.z_max = -1e9;
        for (const auto& p : verts) {
            r.bbox.expand(p);
            r.z_min = std::min(r.z_min, p.z);
            r.z_max = std::max(r.z_max, p.z);
        }
        if (r.area_planta_m2 > 1e-4) {
            roofs.push_back(std::move(r));
        }
    };

    if (cfg.aplicar_sobre_panyos) {
        for (const auto& pan : obra.estructura().panyos) {
            push_if_roof(false, pan.id, pan.vertices);
        }
    }
    if (cfg.aplicar_sobre_laminas) {
        for (const auto& lam : obra.estructura().laminas) {
            push_if_roof(true, lam.id, lam.vertices);
        }
    }

    auto emit_snow_zone = [&](const RoofSurfaceDesc& r,
                              const std::string& hip,
                              const std::string& tipo_z,
                              const std::vector<core::Vec3d>& poly,
                              double mu_a,
                              double mu_b,
                              double q_a,
                              double q_b,
                              bool trap,
                              const core::Vec3d& orig_ley = {},
                              const core::Vec3d& dir_ley = {1.0, 0.0, 0.0},
                              double ls_m = 0.0) {
        const double area_pl = poly_area_3d(poly) * r.normal_up.z;
        if (area_pl < 1e-4 || (q_a < 1e-5 && q_b < 1e-5)) return;
        ZonaSuperficialNieveLluvia3d z{};
        z.es_lamina = r.es_lamina;
        z.entidad_id = r.id;
        z.codigo_hipotesis = hip;
        z.tipo_zona = tipo_z;
        z.poligono_3d = poly;
        z.area_planta_m2 = area_pl;
        z.pendiente_alpha_deg = r.pitch_deg;
        z.mu_inicio = mu_a;
        z.mu_fin = mu_b;
        z.q_proy_inicio_kn_m2 = q_a;
        z.q_proy_fin_kn_m2 = q_b;
        z.es_trapecial_variable = trap;
        z.punto_origen_ley = orig_ley;
        z.dir_avance_ley = dir_ley;
        z.longitud_ventisquero_ls_m = ls_m;
        res.zonas_superficiales.push_back(std::move(z));
    };

    if (res.sk_terreno_kn_m2 > 1e-5 && !roofs.empty()) {
        // -----------------------------------------------------------------
        // ESTADO 1: Nieve Uniforme sin redistribución (`N_Unif`)
        // -----------------------------------------------------------------
        if (cfg.generar_estado_uniforme) {
            for (const auto& r : roofs) {
                const double mu1 = calcular_coeficiente_forma_mu1(cfg, r.pitch_deg);
                const double ros = (r.pitch_deg <= 5.0) ? res.sobrecarga_lluvia_sobre_nieve_kn_m2 : 0.0;
                const double q_u = mu1 * base_factor * res.sk_terreno_kn_m2 + ros;
                emit_snow_zone(r, "N_Unif", "Uniforme", r.vertices, mu1, mu1, q_u, q_u, false);
            }
        }

        // -----------------------------------------------------------------
        // ESTADO 2: Redistribución asimétrica en cubiertas inclinadas (`N_Asim+`, `N_Asim-`)
        //           EN 1991-1-3 §5.3.3 Caso (ii)/(iii): 0.5·μ1 barlovento / 1.0·μ1 sotavento
        // -----------------------------------------------------------------
        if (cfg.generar_redistribucion_asimetrica) {
            bool has_pos_slope = false, has_neg_slope = false;
            core::Vec3d ref_axis{1.0, 0.0, 0.0};
            for (const auto& r : roofs) {
                if (r.pitch_deg >= 6.0) {
                    const core::Vec3d nh = {r.normal_up.x, r.normal_up.y, 0.0};
                    if (nh.norm_sq() > 1e-6) {
                        if (std::abs(nh.y) > std::abs(nh.x)) ref_axis = {0.0, 1.0, 0.0};
                        const double d = nh.dot(ref_axis);
                        if (d > 0.05) has_pos_slope = true;
                        if (d < -0.05) has_neg_slope = true;
                    }
                }
            }
            if (has_pos_slope && has_neg_slope) {
                for (int sgn : {+1, -1}) {
                    const std::string hip_asim = (sgn > 0) ? "N_Asim1" : "N_Asim2";
                    for (const auto& r : roofs) {
                        const double mu1 = calcular_coeficiente_forma_mu1(cfg, r.pitch_deg);
                        double factor_asim = 1.0;
                        if (r.pitch_deg >= 6.0) {
                            const double side = r.normal_up.dot(ref_axis) * static_cast<double>(sgn);
                            factor_asim = (side < 0.0) ? 0.50 : (is_asce_family ? 1.15 : 1.00);
                        }
                        const double mu_eff = mu1 * factor_asim;
                        const double q_a = mu_eff * base_factor * res.sk_terreno_kn_m2;
                        emit_snow_zone(r, hip_asim, (factor_asim < 0.75 ? "Asim-0.5u1" : "Asim-1.0u1"),
                                       r.vertices, mu_eff, mu_eff, q_a, q_a, false);
                    }
                }
            }
        }

        // -----------------------------------------------------------------
        // ESTADO 3: Acumulaciones Locales / Ventisqueros 3D (`N_Ventisq`)
        //           3.a Limahoyas / naves adosadas (`ctedefcarganv_carga_de_cubierta_baja_de_limahoya`)
        //           3.b Salto de cubierta / cubierta baja adosada a cuerpo alto (`EN 1991-1-3 §5.3.6`)
        //           3.c Petos perimetrales (`ctedefcarganv_carga_con_parapeto`)
        // -----------------------------------------------------------------
        struct DriftDirective {
            core::Vec3d origin;
            core::Vec3d inward_dir; ///< Vector horizontal unitario desde el obstáculo/limahoya hacia el interior de la cubierta
            double ls_m{0.0};
            double mu_peak{0.8};
            std::string label;
        };
        std::vector<std::optional<DriftDirective>> drift_per_roof(roofs.size());

        // 3.a Detección automática de Limahoyas (arista compartida entre dos faldones cuyas pendientes descienden hacia la arista)
        if (cfg.generar_acumulacion_limahoyas) {
            for (std::size_t i = 0; i < roofs.size(); ++i) {
                for (std::size_t j = i + 1; j < roofs.size(); ++j) {
                    const auto& ri = roofs[i];
                    const auto& rj = roofs[j];
                    if (ri.pitch_deg < 4.0 && rj.pitch_deg < 4.0) continue;

                    // Buscar arista común (tolerancia 0.10 m)
                    for (std::size_t ei = 0; ei < ri.vertices.size(); ++ei) {
                        const core::Vec3d& a1 = ri.vertices[ei];
                        const core::Vec3d& a2 = ri.vertices[(ei + 1) % ri.vertices.size()];
                        if ((a2 - a1).norm() < 0.30) continue;

                        for (std::size_t ej = 0; ej < rj.vertices.size(); ++ej) {
                            const core::Vec3d& b1 = rj.vertices[ej];
                            const core::Vec3d& b2 = rj.vertices[(ej + 1) % rj.vertices.size()];
                            const bool match_dir = ((a1 - b1).norm() < 0.12 && (a2 - b2).norm() < 0.12);
                            const bool match_rev = ((a1 - b2).norm() < 0.12 && (a2 - b1).norm() < 0.12);
                            if (!match_dir && !match_rev) continue;

                            const core::Vec3d edge_mid = (a1 + a2) * 0.5;
                            core::Vec3d in_i = {ri.centroid.x - edge_mid.x, ri.centroid.y - edge_mid.y, 0.0};
                            core::Vec3d in_j = {rj.centroid.x - edge_mid.x, rj.centroid.y - edge_mid.y, 0.0};
                            if (in_i.norm_sq() < 1e-6 || in_j.norm_sq() < 1e-6) continue;
                            in_i = in_i.normalized();
                            in_j = in_j.normalized();

                            // Es limahoya (valle cóncavo) si al alejarse de la arista hacia el centro de ambos faldones la cota Z SUBE!
                            if (ri.centroid.z > edge_mid.z + 0.05 && rj.centroid.z > edge_mid.z + 0.05) {
                                ++res.limahoyas_detectadas;
                                const double alpha_avg = 0.5 * (ri.pitch_deg + rj.pitch_deg);
                                const double mu2_val = calcular_coeficiente_limahoya_mu2(alpha_avg);
                                const double bi = std::max(2.0, (ri.centroid - edge_mid).norm() * 2.0);
                                const double bj = std::max(2.0, (rj.centroid - edge_mid).norm() * 2.0);
                                const double ls_i = std::clamp(bi / 3.0, 1.2, 5.0);
                                const double ls_j = std::clamp(bj / 3.0, 1.2, 5.0);
                                drift_per_roof[i] = DriftDirective{edge_mid, in_i, ls_i, mu2_val, "Limahoya"};
                                drift_per_roof[j] = DriftDirective{edge_mid, in_j, ls_j, mu2_val, "Limahoya"};
                            }
                        }
                    }
                }
            }
        }

        // 3.b Detección automática de Salto de Cubierta (cubierta baja adosada a cubierta alta con Δh >= 0.60 m)
        if (cfg.generar_acumulacion_saltos_cubierta) {
            for (std::size_t low_i = 0; low_i < roofs.size(); ++low_i) {
                const auto& r_low = roofs[low_i];
                for (std::size_t hi_j = 0; hi_j < roofs.size(); ++hi_j) {
                    if (low_i == hi_j) continue;
                    const auto& r_hi = roofs[hi_j];
                    const double dh = r_hi.z_min - r_low.z_max;
                    if (dh < 0.60) continue; // Requiere salto neto >= 0.60 m

                    // Comprobar adyacencia horizontal entre las envolventes XY (<= 1.50 m)
                    const double dx_gap = std::max({0.0, r_low.bbox.min_pt.x - r_hi.bbox.max_pt.x, r_hi.bbox.min_pt.x - r_low.bbox.max_pt.x});
                    const double dy_gap = std::max({0.0, r_low.bbox.min_pt.y - r_hi.bbox.max_pt.y, r_hi.bbox.min_pt.y - r_low.bbox.max_pt.y});
                    if (dx_gap > 1.50 || dy_gap > 1.50) continue;

                    core::Vec3d dir_step = {r_low.centroid.x - r_hi.centroid.x, r_low.centroid.y - r_hi.centroid.y, 0.0};
                    if (dir_step.norm_sq() < 1e-6) continue;
                    // Alinear al eje principal de separación (X o Y) para corte ortogonal limpio contra el paramento alto
                    if (std::abs(dir_step.x) >= std::abs(dir_step.y)) {
                        dir_step = {dir_step.x >= 0.0 ? 1.0 : -1.0, 0.0, 0.0};
                    } else {
                        dir_step = {0.0, dir_step.y >= 0.0 ? 1.0 : -1.0, 0.0};
                    }

                    // Punto más próximo de la cubierta baja al paramento alto
                    double s_min_low = 1e9, s_max_low = -1e9;
                    for (const auto& p : r_low.vertices) {
                        const double s = p.dot(dir_step);
                        s_min_low = std::min(s_min_low, s);
                        s_max_low = std::max(s_max_low, s);
                    }
                    double s_min_hi = 1e9, s_max_hi = -1e9;
                    for (const auto& p : r_hi.vertices) {
                        const double s = p.dot(dir_step);
                        s_min_hi = std::min(s_min_hi, s);
                        s_max_hi = std::max(s_max_hi, s);
                    }
                    const double b1 = std::max(2.0, s_max_hi - s_min_hi);
                    const double b2 = std::max(2.0, s_max_low - s_min_low);
                    // EN 1991-1-3 §5.3.6: l_s = clamp(2 * h, 5 m, 15 m), acotado a b2
                    const double ls = std::min(b2, std::clamp(2.0 * dh, 5.0, 15.0));
                    const double mu_s = (r_hi.pitch_deg > 15.0 && !cfg.impedimento_deslizamiento_faldones)
                                            ? (0.50 * calcular_coeficiente_forma_mu1(cfg, r_hi.pitch_deg) * b1 / std::max(1.0, ls))
                                            : 0.0;
                    const double gamma_snow = std::max(1.5, cfg.peso_especifico_nieve_kn_m3);
                    const double mu_w_max = std::min(4.0, (gamma_snow * dh) / std::max(0.20, res.sk_terreno_kn_m2));
                    const double mu_w = std::clamp((b1 + b2) / (2.0 * dh), 0.80, std::max(0.80, mu_w_max));
                    const double mu_tot = std::clamp(mu_s + mu_w, 0.85, 4.50);

                    const core::Vec3d step_origin = dir_step * s_min_low;
                    ++res.saltos_cubierta_detectados;
                    drift_per_roof[low_i] = DriftDirective{step_origin, dir_step, ls, mu_tot, "Salto-Cota"};
                    break;
                }
            }
        }

        // 3.c Acumulación en Petos Perimetrales (`ctedefcarganv_carga_con_parapeto`, EN 1991-1-3 §6.2)
        if (cfg.generar_acumulacion_petos_obstaculos && cfg.altura_peto_cubierta_m >= 0.25) {
            const double hp = cfg.altura_peto_cubierta_m;
            const double gamma_snow = std::max(1.5, cfg.peso_especifico_nieve_kn_m3);
            const double mu2_peto = std::clamp((2.0 * gamma_snow * hp) / std::max(0.20, res.sk_terreno_kn_m2), 0.85, 2.00);
            const double ls_peto = std::clamp(2.0 * hp, 2.0, 5.0);

            for (std::size_t i = 0; i < roofs.size(); ++i) {
                if (!drift_per_roof[i].has_value() && roofs[i].pitch_deg <= 12.0) {
                    const core::Vec3d orig = {roofs[i].bbox.min_pt.x, roofs[i].bbox.min_pt.y, roofs[i].z_min};
                    drift_per_roof[i] = DriftDirective{orig, {1.0, 0.0, 0.0}, ls_peto, mu2_peto, "Peto"};
                }
            }
        }

        bool any_drift = false;
        for (const auto& d : drift_per_roof) {
            if (d.has_value()) { any_drift = true; break; }
        }

        if (any_drift) {
            for (std::size_t i = 0; i < roofs.size(); ++i) {
                const auto& r = roofs[i];
                const double mu1 = calcular_coeficiente_forma_mu1(cfg, r.pitch_deg);
                const double q_base = mu1 * base_factor * res.sk_terreno_kn_m2;

                if (!drift_per_roof[i].has_value()) {
                    emit_snow_zone(r, "N_Ventisq", "Uniforme-Comp", r.vertices, mu1, mu1, q_base, q_base, false);
                } else {
                    const auto& dr = *drift_per_roof[i];
                    const double q_peak = std::max(q_base, dr.mu_peak * base_factor * res.sk_terreno_kn_m2);
                    const auto poly_drift = clip_slab_3d(r.vertices, dr.origin, dr.inward_dir, -0.50, dr.ls_m);
                    const auto poly_rest  = clip_slab_3d(r.vertices, dr.origin, dr.inward_dir, dr.ls_m, 1000.0);

                    if (!poly_drift.empty()) {
                        emit_snow_zone(r, "N_Ventisq", dr.label, poly_drift,
                                       dr.mu_peak, mu1, q_peak, q_base, true,
                                       dr.origin, dr.inward_dir, dr.ls_m);
                    }
                    if (!poly_rest.empty()) {
                        emit_snow_zone(r, "N_Ventisq", "Resto-Cub", poly_rest,
                                       mu1, mu1, q_base, q_base, false);
                    }
                }
            }
        }

        // 3.d Nieve colgante en bordes de alero (`ctnieve_carga_lineal_voladizo`, EN 1991-1-3 §6.3: s_e = k * s^2 / γ)
        if (cfg.incluir_nieve_colgante_aleros) {
            double z_eave_target = 1e9;
            for (const auto& r : roofs) z_eave_target = std::min(z_eave_target, r.z_min);
            const double s_roof = 0.80 * base_factor * res.sk_terreno_kn_m2;
            const double d_m = std::clamp(cfg.espesor_nieve_alero_d_m, 0.15, 1.50);
            const double k_irreg = std::min(4.0, 3.0 / d_m);
            const double se_kn_m = std::max(0.05, k_irreg * s_roof * s_roof / 3.0);

            for (const auto& b : obra.estructura().barras) {
                const auto* ni = obra.find_nudo(b.nudo_inicial_id);
                const auto* nf = obra.find_nudo(b.nudo_final_id);
                if (!ni || !nf) continue;
                if (std::abs(ni->pos.z - z_eave_target) < 0.15 &&
                    std::abs(nf->pos.z - z_eave_target) < 0.15 &&
                    (nf->pos - ni->pos).norm() > 0.50) {
                    CargaLinealHieloAlero3d cl{};
                    cl.barra_id = b.id;
                    cl.codigo_hipotesis = "N_Unif";
                    cl.concepto = "Nieve colgante en borde de alero (EN 1991-1-3 §6.3)";
                    cl.q_vertical_kn_m = se_kn_m;
                    res.cargas_lineales.push_back(std::move(cl));
                }
            }
        }
    }

    // 4. Acción de Manguito de Hielo Atmosférico en Perfiles / Celosías 3D (`ASCE 7-22 Cap. 10`)
    if (cfg.generar_hielo_atmosferico_barras && cfg.espesor_radial_hielo_t0_mm > 0.1) {
        for (const auto& b : obra.estructura().barras) {
            const auto* ni = obra.find_nudo(b.nudo_inicial_id);
            const auto* nf = obra.find_nudo(b.nudo_final_id);
            if (!ni || !nf) continue;
            const double z_mid = 0.5 * (ni->pos.z + nf->pos.z);
            auto ice_load = evaluar_manguito_hielo_barra(cfg, b, z_mid);
            if (ice_load.q_vertical_kn_m > 1e-5) {
                res.cargas_lineales.push_back(std::move(ice_load));
            }
        }
    }

    // 5. Sobrecarga Hidrostática de Lluvia / Embalsamiento (`Q_Lluvia`) en cubiertas de baja pendiente (α <= 8°)
    if (cfg.generar_sobrecarga_lluvia && res.q_lluvia_embalsamiento_kn_m2 > 1e-4) {
        for (const auto& r : roofs) {
            if (r.pitch_deg <= 8.0) {
                emit_snow_zone(r, "Q_Lluvia", "Lluvia-Embals", r.vertices,
                               1.0, 1.0, res.q_lluvia_embalsamiento_kn_m2, res.q_lluvia_embalsamiento_kn_m2, false);
            }
        }
    }

    return res;
}

ResumenGeneracionNieveHielo3d SnowIceMunicipal3dEngine::aplicar_a_obra(
    model::Obra& obra,
    const ConfiguracionNieveHieloGlobal3d& cfg
) {
    // 1. Limpiar hipótesis y cargas generadas previamente por este asistente (`[Nieve3D]`)
    if (cfg.reemplazar_nieve_hielo_previo_3d) {
        std::unordered_set<std::uint32_t> old_hips;
        for (const auto& h : obra.estructura().hipotesis) {
            if (h.descripcion.find("[Nieve3D]") != std::string::npos) {
                old_hips.insert(h.id);
            }
        }
        if (!old_hips.empty()) {
            auto& est = obra.estructura_mut();
            est.cargas_superficiales.erase(
                std::remove_if(est.cargas_superficiales.begin(), est.cargas_superficiales.end(),
                               [&](const model::CargaSuperficialPanyo& c) { return old_hips.count(c.hipotesis_id) > 0; }),
                est.cargas_superficiales.end());
            est.cargas_laminas.erase(
                std::remove_if(est.cargas_laminas.begin(), est.cargas_laminas.end(),
                               [&](const model::CargaLamina3d& c) { return old_hips.count(c.hipotesis_id) > 0; }),
                est.cargas_laminas.end());
            est.cargas_lineales.erase(
                std::remove_if(est.cargas_lineales.begin(), est.cargas_lineales.end(),
                               [&](const model::CargaLinealBarra& c) { return old_hips.count(c.hipotesis_id) > 0; }),
                est.cargas_lineales.end());
            est.hipotesis.erase(
                std::remove_if(est.hipotesis.begin(), est.hipotesis.end(),
                               [&](const model::HipotesisCargaObra& h) { return old_hips.count(h.id) > 0; }),
                est.hipotesis.end());
        }
    }

    ResumenGeneracionNieveHielo3d res = calcular_previsualizacion(obra, cfg);

    // 2. Resolver o crear hipótesis (`grupo_incompatibilidad = 302` para estados alternativos de nieve)
    constexpr std::uint32_t kGrupoIncompNieve3d = 302;
    std::vector<std::pair<std::string, std::uint32_t>> hip_map;
    auto resolve_or_create_hip = [&](const std::string& code) -> std::uint32_t {
        for (const auto& kv : hip_map) {
            if (kv.first == code) return kv.second;
        }
        std::uint8_t nat = static_cast<std::uint8_t>(NaturalezaHipotesis::Nieve);
        std::uint8_t disp = static_cast<std::uint8_t>(DisposicionHipotesis::Incompatible);
        std::uint32_t grp = kGrupoIncompNieve3d;
        std::string label = "Sobrecarga de Nieve " + code;

        if (code == "H_Hielo") {
            nat = static_cast<std::uint8_t>(NaturalezaHipotesis::Nieve);
            disp = static_cast<std::uint8_t>(DisposicionHipotesis::Compatible);
            grp = 0;
            label = "Manguito de Hielo Atmosférico en Perfiles";
        } else if (code == "Q_Lluvia") {
            nat = static_cast<std::uint8_t>(NaturalezaHipotesis::SobrecargaUso);
            disp = static_cast<std::uint8_t>(DisposicionHipotesis::Compatible);
            grp = 0;
            label = "Sobrecarga Hidrostática de Lluvia y Embalsamiento";
        }

        const std::string desc = "[Nieve3D] " + label + " — " + cfg.municipio_seleccionado +
                                 " (" + std::string(nombre_norma(cfg.norma)) + ")";
        const std::uint32_t hid = obra.add_hipotesis_carga(
            code, desc, nat, disp,
            static_cast<std::uint8_t>(CodigoCategoriaUso::G1_CubiertaConservacion),
            grp, true);
        hip_map.push_back({code, hid});
        ++res.hipotesis_creadas;
        return hid;
    };

    // 3. Emitir zonas superficiales en `Panyo3d` (`ProyeccionPlanta` + ley lineal exacta en ventisqueros) y `Lamina3d`
    auto& est_mut = obra.estructura_mut();
    for (const auto& zs : res.zonas_superficiales) {
        const std::uint32_t hid = resolve_or_create_hip(zs.codigo_hipotesis);

        if (!zs.es_lamina) {
            model::CargaSuperficialPanyo cs{};
            cs.id = est_mut.next_carga_sup_id++;
            cs.panyo_id = zs.entidad_id;
            cs.hipotesis_id = hid;
            cs.direccion = {0.0, 0.0, -1.0};
            cs.en_ejes_locales_panyo = false;
            cs.sistema_ejes = model::SistemaEjesCarga::ProyeccionPlanta;
            cs.ambito = model::AmbitoCargaSuperficial::PoligonalEnZona;
            cs.poligono_zona = zs.poligono_3d;
            cs.descripcion_zona = zs.codigo_hipotesis + " [" + zs.tipo_zona + "]";

            if (zs.es_trapecial_variable && zs.longitud_ventisquero_ls_m > 1e-4) {
                // q(x, y) = q_peak + slope * ((x - x0)*dx + (y - y0)*dy)
                const double slope = (zs.q_proy_fin_kn_m2 - zs.q_proy_inicio_kn_m2) / zs.longitud_ventisquero_ls_m;
                const double dx = zs.dir_avance_ley.x;
                const double dy = zs.dir_avance_ley.y;
                const double q0 = zs.q_proy_inicio_kn_m2 - slope * (zs.punto_origen_ley.x * dx + zs.punto_origen_ley.y * dy);

                cs.es_variable = true;
                cs.modo_ley_variable = model::ModoLeyVariableCargaSuperficial::LinealCoeficientes;
                cs.ley_en_coordenadas_globales_xy = true;
                cs.valor_kn_m2 = q0;
                cs.valor_q2_kn_m2 = zs.q_proy_fin_kn_m2;
                cs.coef_lineal_a = slope * dx;
                cs.coef_lineal_b = slope * dy;
                cs.coef_lineal_c = 0.0;
            } else {
                cs.es_variable = false;
                cs.valor_kn_m2 = zs.q_proy_inicio_kn_m2;
            }

            est_mut.cargas_superficiales.push_back(std::move(cs));
            ++res.cargas_panyos_creadas;
        } else {
            model::CargaLamina3d cl{};
            cl.lamina_id = zs.entidad_id;
            cl.hipotesis_id = hid;
            cl.tipo = model::TipoCargaLamina::SuperficialSubpoligono;
            cl.sistema_ejes = model::SistemaEjesCarga::ProyeccionPlanta;
            // En subpolígono de lámina MEF, si es trapecial empleamos la ordenada media exacta 0.5*(q_ini + q_fin) o subdividimos en 2 escalones
            if (zs.es_trapecial_variable && zs.longitud_ventisquero_ls_m > 0.20) {
                const double half_ls = 0.5 * zs.longitud_ventisquero_ls_m;
                const auto p_hi = clip_slab_3d(zs.poligono_3d, zs.punto_origen_ley, zs.dir_avance_ley, -0.50, half_ls);
                const auto p_lo = clip_slab_3d(zs.poligono_3d, zs.punto_origen_ley, zs.dir_avance_ley, half_ls, zs.longitud_ventisquero_ls_m + 0.50);
                if (!p_hi.empty() && !p_lo.empty()) {
                    cl.valor_kn_m2_o_kn = 0.75 * zs.q_proy_inicio_kn_m2 + 0.25 * zs.q_proy_fin_kn_m2;
                    cl.direccion = {0.0, 0.0, -1.0};
                    cl.subpoligono = p_hi;
                    obra.add_carga_lamina(cl);
                    ++res.cargas_laminas_creadas;

                    cl.valor_kn_m2_o_kn = 0.25 * zs.q_proy_inicio_kn_m2 + 0.75 * zs.q_proy_fin_kn_m2;
                    cl.subpoligono = p_lo;
                    obra.add_carga_lamina(cl);
                    ++res.cargas_laminas_creadas;
                    continue;
                }
            }
            cl.valor_kn_m2_o_kn = zs.es_trapecial_variable
                                      ? (0.5 * (zs.q_proy_inicio_kn_m2 + zs.q_proy_fin_kn_m2))
                                      : zs.q_proy_inicio_kn_m2;
            cl.direccion = {0.0, 0.0, -1.0};
            cl.subpoligono = zs.poligono_3d;
            obra.add_carga_lamina(cl);
            ++res.cargas_laminas_creadas;
        }
    }

    // 4. Emitir cargas lineales de manguito de hielo y nieve colgante en aleros
    for (const auto& cl_ice : res.cargas_lineales) {
        const std::uint32_t hid = resolve_or_create_hip(cl_ice.codigo_hipotesis);
        obra.add_carga_lineal_barra(
            cl_ice.barra_id, hid,
            cl_ice.q_vertical_kn_m, cl_ice.q_vertical_kn_m,
            {0.0, 0.0, -1.0}, false);
        ++res.cargas_lineales_hielo_alero_creadas;
    }

    // 5. Sincronizar reparto exacto de paños a barras portantes
    if (res.cargas_panyos_creadas > 0) {
        obra.actualizar_reparto_cargas_panyos_a_barras();
    }

    if (!hip_map.empty()) {
        obra.estructura_mut().config_vis_cargas.hipotesis_activa_vista_id = hip_map.front().second;
    }
    return res;
}

std::string SnowIceMunicipal3dEngine::generar_listado_justificativo(
    const model::Obra& obra,
    const ConfiguracionNieveHieloGlobal3d& cfg,
    const ResumenGeneracionNieveHielo3d& resumen
) {
    std::ostringstream os;
    os << std::fixed << std::setprecision(3);
    os << "================================================================================\n";
    os << "JUSTIFICACION NORMATIVA DE NIEVE 3D, VENTISQUEROS, HIELO, LLUVIA Y MUNICIPIO\n";
    os << "Obra: " << obra.datos_generales().clave << " - " << obra.datos_generales().descripcion << "\n";
    os << "Emplazamiento: " << cfg.municipio_seleccionado << " (" << cfg.provincia_seleccionada
       << ", " << nombre_pais(cfg.pais) << ") — Altitud: " << cfg.altitud_emplazamiento_m << " m\n";
    os << "Normativa activa: " << nombre_norma(cfg.norma) << "\n";
    os << "================================================================================\n\n";

    os << "1. PARAMETROS CLIMATICOS DEL TERMINO MUNICIPAL (pobesp.dll / bpzonmap.dll)\n";
    os << "   - Zona climatica invernal / region     : Zona " << static_cast<int>(cfg.zona_climatica_nieve) << "\n";
    os << "   - Carga de nieve en terreno s_k / p_g  : " << resumen.sk_terreno_kn_m2 << " kN/m^2\n";
    os << "   - Coef. exposicion C_e / termico C_t   : " << resumen.ce_exposicion << " / " << resumen.ct_termico << "\n";
    if (resumen.sobrecarga_lluvia_sobre_nieve_kn_m2 > 0.0) {
        os << "   - Sobrecarga lluvia sobre nieve        : +" << resumen.sobrecarga_lluvia_sobre_nieve_kn_m2 << " kN/m^2\n";
    }
    os << "   - Intensidad pluviometrica (i_100)     : " << cfg.intensidad_pluviometrica_mm_h
       << " mm/h -> R_lluvia = " << resumen.q_lluvia_embalsamiento_kn_m2 << " kN/m^2\n\n";

    os << "2. DETECCION GEOMETRICA 3D DE VENTISQUEROS, HIELO Y LLUVIA\n";
    os << "   - Limahoyas interiores detectadas      : " << resumen.limahoyas_detectadas << "\n";
    os << "   - Saltos de cota entre cubiertas       : " << resumen.saltos_cubierta_detectados << "\n";
    os << "   - Hipotesis creadas ([Nieve3D])        : " << resumen.hipotesis_creadas << "\n";
    os << "   - Zonas superficiales en Panos         : " << resumen.cargas_panyos_creadas << "\n";
    os << "   - Zonas superficiales en Laminas MEF   : " << resumen.cargas_laminas_creadas << "\n";
    os << "   - Barras con manguito de hielo / alero : " << resumen.cargas_lineales_hielo_alero_creadas << "\n\n";

    const std::size_t max_z = std::min<std::size_t>(20, resumen.zonas_superficiales.size());
    for (std::size_t i = 0; i < max_z; ++i) {
        const auto& z = resumen.zonas_superficiales[i];
        os << "   [" << (z.es_lamina ? "Lamina L" : "Pano P") << z.entidad_id << "] "
           << std::setw(10) << std::left << z.codigo_hipotesis
           << " | " << std::setw(13) << z.tipo_zona
           << " | A_pl=" << std::setw(6) << std::right << z.area_planta_m2 << " m2"
           << " | alpha=" << std::setw(5) << z.pendiente_alpha_deg << " deg"
           << " | q=" << std::setw(6) << z.q_proy_inicio_kn_m2;
        if (z.es_trapecial_variable) {
            os << "->" << std::setw(5) << z.q_proy_fin_kn_m2 << " (ls=" << z.longitud_ventisquero_ls_m << " m)";
        }
        os << " kN/m2\n";
    }
    return os.str();
}

} // namespace cypeclon::codes
