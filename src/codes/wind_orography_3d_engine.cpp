#include "codes/wind_orography_3d_engine.hpp"
#include "model/shells_panels_loads.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <numbers>
#include <sstream>
#include <unordered_set>

namespace cypeclon::codes {

namespace {

struct RoughnessParamsEc1 {
    double z0_m{0.30};
    double zmin_m{5.0};
    double kr{0.215};
    double alpha_asce{9.5};
    double zg_asce_m{274.32};
};

RoughnessParamsEc1 roughness_params(GradoAsperezaEntorno g) noexcept {
    switch (g) {
        case GradoAsperezaEntorno::GradoI_BordeMar:
            return {0.005, 1.0, 0.160, 11.5, 213.36}; // EC1 Cat 0/I, ASCE Exp D
        case GradoAsperezaEntorno::GradoII_RuralLlano:
            return {0.050, 2.0, 0.190, 9.5,  274.32}; // EC1 Cat II, ASCE Exp C
        case GradoAsperezaEntorno::GradoIII_RuralAccidentado:
            return {0.300, 5.0, 0.215, 7.0,  365.76}; // EC1 Cat III, ASCE Exp B
        case GradoAsperezaEntorno::GradoIV_UrbanaIndustrial:
            return {1.000, 10.0, 0.234, 7.0, 365.76}; // EC1 Cat IV, ASCE Exp B
        case GradoAsperezaEntorno::GradoV_CentroGrandesCiudades:
            return {2.000, 15.0, 0.250, 5.5, 457.20}; // CTE V / Centros densos
    }
    return {0.300, 5.0, 0.215, 7.0, 365.76};
}

bool es_norma_familia_asce(NormaVientoGlobal3d n) noexcept {
    return n == NormaVientoGlobal3d::ASCE_7_22_USA ||
           n == NormaVientoGlobal3d::CIRSOC_102_2025 ||
           n == NormaVientoGlobal3d::NSR_10_Colombia ||
           n == NormaVientoGlobal3d::NCh_432_Chile;
}

double polygon_area_3d(const std::vector<core::Vec3d>& pts) noexcept {
    if (pts.size() < 3) return 0.0;
    core::Vec3d sum{0.0, 0.0, 0.0};
    const core::Vec3d& p0 = pts.front();
    for (std::size_t i = 1; i + 1 < pts.size(); ++i) {
        sum = sum + (pts[i] - p0).cross(pts[i + 1] - p0);
    }
    return 0.5 * sum.norm();
}

core::Vec3d polygon_centroid_3d(const std::vector<core::Vec3d>& pts) noexcept {
    if (pts.empty()) return {0.0, 0.0, 0.0};
    if (pts.size() < 3) {
        core::Vec3d c{0.0, 0.0, 0.0};
        for (const auto& p : pts) c = c + p;
        return c * (1.0 / static_cast<double>(pts.size()));
    }
    const core::Vec3d& p0 = pts.front();
    core::Vec3d weighted_sum{0.0, 0.0, 0.0};
    double area_sum = 0.0;
    for (std::size_t i = 1; i + 1 < pts.size(); ++i) {
        const double tri_area2 = (pts[i] - p0).cross(pts[i + 1] - p0).norm();
        if (tri_area2 > 1e-14) {
            const core::Vec3d tri_cent = (p0 + pts[i] + pts[i + 1]) * (1.0 / 3.0);
            weighted_sum = weighted_sum + tri_cent * tri_area2;
            area_sum += tri_area2;
        }
    }
    if (area_sum > 1e-12) {
        return weighted_sum * (1.0 / area_sum);
    }
    core::Vec3d c{0.0, 0.0, 0.0};
    for (const auto& p : pts) c = c + p;
    return c * (1.0 / static_cast<double>(pts.size()));
}

core::Vec3d polygon_unit_normal_3d(const std::vector<core::Vec3d>& pts) noexcept {
    if (pts.size() < 3) return {0.0, 0.0, 1.0};
    core::Vec3d sum{0.0, 0.0, 0.0};
    const core::Vec3d& p0 = pts.front();
    for (std::size_t i = 1; i + 1 < pts.size(); ++i) {
        sum = sum + (pts[i] - p0).cross(pts[i + 1] - p0);
    }
    if (sum.norm_sq() < 1e-16) return {0.0, 0.0, 1.0};
    return sum.normalized();
}

double polygon_max_z(const std::vector<core::Vec3d>& pts) noexcept {
    double zmax = 0.0;
    bool first = true;
    for (const auto& p : pts) {
        if (first || p.z > zmax) {
            zmax = p.z;
            first = false;
        }
    }
    return zmax;
}

// Recorta un polígono 3D a una banda [a_min, a_max] medida según el vector unitario `dir` desde `origin`
std::vector<core::Vec3d> clip_polygon_slab_3d(
    const std::vector<core::Vec3d>& poly,
    const core::Vec3d& origin,
    const core::Vec3d& dir,
    double a_min,
    double a_max
) {
    if (poly.size() < 3 || a_max <= a_min + 1e-7) return {};
    auto step1 = WindOrography3dEngine::recortar_poligono_semiespacio_3d(poly, origin, dir, a_min, false);
    if (step1.size() < 3) return {};
    return WindOrography3dEngine::recortar_poligono_semiespacio_3d(step1, origin, dir, a_max, true);
}

// Interpolación lineal en tabla
double lerp_clamped(double x, double x0, double x1, double y0, double y1) noexcept {
    if (std::abs(x1 - x0) < 1e-12) return y0;
    const double t = std::clamp((x - x0) / (x1 - x0), 0.0, 1.0);
    return y0 + t * (y1 - y0);
}

// Coeficientes c_pe,10 de cubierta a dos aguas (EN 1991-1-4 Tabla 7.4a / CTE DB SE-AE) para θ = 0° (perpendicular a cumbrera)
struct RoofSlopeCoeffs {
    double cpe_F{-1.7};
    double cpe_G{-1.2};
    double cpe_H{-0.6};
    double cpe_J{-0.6};
    double cpe_I{-0.5};
};

RoofSlopeCoeffs roof_cpe_table(double pitch_deg, double hp_over_h) noexcept {
    const double a = std::clamp(pitch_deg, 0.0, 75.0);
    if (a < 5.0) {
        // Cubierta plana con o sin peto (EN 1991-1-4 Tabla 7.2: h_p/h = 0, 0.025, 0.05, 0.10)
        const double r = std::clamp(hp_over_h, 0.0, 0.12);
        const double f = lerp_clamped(r, 0.0, 0.10, -1.8, -1.2);
        const double g = lerp_clamped(r, 0.0, 0.10, -1.2, -0.8);
        return {f, g, -0.7, -0.2, -0.2};
    }
    if (a <= 15.0) {
        return {
            lerp_clamped(a, 5.0, 15.0, -1.7, -0.9),
            lerp_clamped(a, 5.0, 15.0, -1.2, -0.8),
            lerp_clamped(a, 5.0, 15.0, -0.6, -0.3),
            lerp_clamped(a, 5.0, 15.0, -0.6, -1.0),
            lerp_clamped(a, 5.0, 15.0, -0.6, -0.4)
        };
    }
    if (a <= 30.0) {
        // Entre 15° y 30° en barlovento tomamos la envolvente de succión/presión característica; a >=22° predomina presión positiva o succión según zona
        return {
            lerp_clamped(a, 15.0, 30.0, -0.9, -0.5),
            lerp_clamped(a, 15.0, 30.0, -0.8, -0.5),
            (a >= 22.0) ? lerp_clamped(a, 15.0, 30.0, 0.2, 0.4) : lerp_clamped(a, 15.0, 30.0, -0.3, -0.2),
            lerp_clamped(a, 15.0, 30.0, -1.0, -0.5),
            -0.4
        };
    }
    if (a <= 45.0) {
        return {
            lerp_clamped(a, 30.0, 45.0, 0.5, 0.7),
            lerp_clamped(a, 30.0, 45.0, 0.5, 0.7),
            lerp_clamped(a, 30.0, 45.0, 0.4, 0.6),
            lerp_clamped(a, 30.0, 45.0, -0.5, -0.3),
            lerp_clamped(a, 30.0, 45.0, -0.4, -0.2)
        };
    }
    return {0.7, 0.7, lerp_clamped(a, 45.0, 75.0, 0.6, 0.8), -0.3, -0.2};
}

std::string codigo_corto_rumbo(RumboVientoCardinal r) {
    switch (r) {
        case RumboVientoCardinal::MasX_0deg:    return "+X";
        case RumboVientoCardinal::MasY_90deg:   return "+Y";
        case RumboVientoCardinal::MenosX_180deg:return "-X";
        case RumboVientoCardinal::MenosY_270deg:return "-Y";
    }
    return "+X";
}

} // namespace

std::string_view WindOrography3dEngine::nombre_norma(NormaVientoGlobal3d norma) noexcept {
    switch (norma) {
        case NormaVientoGlobal3d::CTE_DB_SE_AE_Espana:           return "CTE DB SE-AE (España)";
        case NormaVientoGlobal3d::EC1_EN1991_1_4_Generico:       return "Eurocódigo 1 EN 1991-1-4 (Genérico)";
        case NormaVientoGlobal3d::EC1_AN_Espana_Portugal_Italia: return "EN 1991-1-4 + AN España / Portugal / NTC Italia";
        case NormaVientoGlobal3d::EC1_AN_Francia_Belgica_UK:     return "EN 1991-1-4 + AN Francia / Bélgica / UK";
        case NormaVientoGlobal3d::NV65_Francia:                  return "Règles NV65 (Francia)";
        case NormaVientoGlobal3d::ASCE_7_22_USA:                 return "ASCE/SEI 7-22 (y 7-05 / 7-10 / 7-16)";
        case NormaVientoGlobal3d::ABNT_NBR_6123_2023:            return "ABNT NBR 6123:2023 (Brasil / Paraguay)";
        case NormaVientoGlobal3d::CIRSOC_102_2025:               return "CIRSOC 102-2025 (Argentina)";
        case NormaVientoGlobal3d::CFE_2020_NTC_CDMX_2023:        return "CFE Viento 2020 / NTC-CDMX 2023 (México)";
        case NormaVientoGlobal3d::NSR_10_Colombia:               return "NSR-10 Título B.6 (Colombia)";
        case NormaVientoGlobal3d::NCh_432_Chile:                 return "NCh432 (Chile)";
        case NormaVientoGlobal3d::IS_875_2015_India:             return "IS 875 Part 3: 2015 (India)";
    }
    return "CTE DB SE-AE (España)";
}

std::string_view WindOrography3dEngine::nombre_rumbo(RumboVientoCardinal rumbo) noexcept {
    switch (rumbo) {
        case RumboVientoCardinal::MasX_0deg:     return "+X (0° — Barlovento X-)";
        case RumboVientoCardinal::MasY_90deg:    return "+Y (90° — Barlovento Y-)";
        case RumboVientoCardinal::MenosX_180deg: return "-X (180° — Barlovento X+)";
        case RumboVientoCardinal::MenosY_270deg: return "-Y (270° — Barlovento Y+)";
    }
    return "+X (0°)";
}

std::string_view WindOrography3dEngine::nombre_orografia(TipoOrografiaTerreno tipo) noexcept {
    switch (tipo) {
        case TipoOrografiaTerreno::TerrenoLlano:           return "Terreno llano (Φ < 0.05)";
        case TipoOrografiaTerreno::ColinaLoma2D:           return "Colina o loma 2D (2D Ridge)";
        case TipoOrografiaTerreno::ColinaConica3D:         return "Colina cónica 3D (3D Hill)";
        case TipoOrografiaTerreno::EscarpaduraAscendente:  return "Escarpadura / Acantilado ascendente";
        case TipoOrografiaTerreno::EscarpaduraDescendente: return "Ladera / Escarpadura descendente";
        case TipoOrografiaTerreno::ValleEncajonado:        return "Valle / Encañonamiento topográfico";
    }
    return "Terreno llano";
}

std::string_view WindOrography3dEngine::nombre_cerramiento(ModoCerramientoViento3d modo) noexcept {
    switch (modo) {
        case ModoCerramientoViento3d::EdificioCerrado_SinHuecos:     return "Cerrado estanco (cpi = 0)";
        case ModoCerramientoViento3d::EdificioConHuecos_MasMenosCpi: return "Con huecos (±cpi simultáneas)";
        case ModoCerramientoViento3d::ParcialmenteAbierto:           return "Hueco dominante / Parcialmente abierto";
        case ModoCerramientoViento3d::MarquesinaAbierta:             return "Marquesina abierta (obstrucción φ)";
    }
    return "Con huecos (±cpi)";
}

std::string_view WindOrography3dEngine::nombre_tipologia_cubierta(TipologiaCubiertaViento tip) noexcept {
    switch (tip) {
        case TipologiaCubiertaViento::AutoDetectada:    return "Detección geométrica 3D automática";
        case TipologiaCubiertaViento::Plana:            return "Cubierta plana (con/sin petos)";
        case TipologiaCubiertaViento::UnAgua:           return "Cubierta a un agua (monopitch)";
        case TipologiaCubiertaViento::DosAguas:         return "Cubierta a dos aguas (duopitch)";
        case TipologiaCubiertaViento::CuatroAguas:      return "Cubierta a cuatro aguas (hipped)";
        case TipologiaCubiertaViento::DienteDeSierra:   return "Cubierta en diente de sierra (multispan)";
        case TipologiaCubiertaViento::BovedaCilindrica: return "Bóveda cilíndrica / curva";
        case TipologiaCubiertaViento::Marquesina:       return "Marquesina aislada abierta";
    }
    return "Detección geométrica 3D automática";
}

core::Vec3d WindOrography3dEngine::vector_direccion_viento(RumboVientoCardinal rumbo) noexcept {
    switch (rumbo) {
        case RumboVientoCardinal::MasX_0deg:     return { 1.0,  0.0, 0.0};
        case RumboVientoCardinal::MasY_90deg:    return { 0.0,  1.0, 0.0};
        case RumboVientoCardinal::MenosX_180deg: return {-1.0,  0.0, 0.0};
        case RumboVientoCardinal::MenosY_270deg: return { 0.0, -1.0, 0.0};
    }
    return {1.0, 0.0, 0.0};
}

ResultadoOrografiaZ WindOrography3dEngine::calcular_factor_orografico(
    NormaVientoGlobal3d norma,
    GradoAsperezaEntorno aspereza,
    const PerfilOrograficoDireccional& perfil,
    double z_sobre_suelo_m
) noexcept {
    ResultadoOrografiaZ out{};
    const double z = std::max(0.5, z_sobre_suelo_m);
    out.z_efectiva_m = z;

    if (perfil.tipo == TipoOrografiaTerreno::TerrenoLlano) {
        return out;
    }

    if (perfil.tipo == TipoOrografiaTerreno::ValleEncajonado) {
        const double fv = std::clamp(perfil.factor_canalizacion_valle, 0.75, 1.35);
        out.co_velocidad = fv;
        out.kzt_presion = fv * fv;
        return out;
    }

    const double H = std::max(0.0, perfil.altura_cresta_h_m);
    const double Lu = std::max(1.0, perfil.longitud_barlovento_lu_m);
    const double Ld = std::max(1.0, perfil.longitud_sotavento_ld_m);
    const double x = perfil.distancia_edificio_x_m;
    const double phi = H / Lu;
    out.pendiente_phi = phi;

    if (phi < 0.05 || H < 0.5) {
        return out;
    }

    // 1. Familia ASCE 7 / CIRSOC 102 / NSR-10 / NCh432: K_zt = (1 + K1 * K2 * K3)^2 (ASCE 7-22 §26.8, Fig. 26.8-1)
    if (es_norma_familia_asce(norma)) {
        const double Lh = Lu; // En ASCE 7 L_h es la distancia a mitad de altura (o L_u/2 si pendiente uniforme; aquí parámetro directo L_u/L_h)
        out.longitud_efectiva_le_m = Lh;
        const double h_over_lh = std::min(0.50, H / Lh);

        double k1_ratio = 1.30; // 2D Ridge Exp C
        double gamma_att = 3.0;
        double mu_up = 1.5;
        double mu_down = 1.5;

        if (perfil.tipo == TipoOrografiaTerreno::EscarpaduraAscendente ||
            perfil.tipo == TipoOrografiaTerreno::EscarpaduraDescendente) {
            k1_ratio = 0.75;
            gamma_att = 2.5;
            mu_up = 1.5;
            mu_down = 4.0;
        } else if (perfil.tipo == TipoOrografiaTerreno::ColinaConica3D) {
            k1_ratio = 0.95;
            gamma_att = 4.0;
            mu_up = 1.5;
            mu_down = 1.5;
        }

        // Ajuste por categoría de exposición (Exp B < Exp C < Exp D según Tabla 26.8-1 ASCE 7)
        double exp_scale = 1.0;
        if (aspereza == GradoAsperezaEntorno::GradoI_BordeMar) {
            exp_scale = 1.18; // Exp D
        } else if (aspereza >= GradoAsperezaEntorno::GradoIII_RuralAccidentado) {
            exp_scale = 0.82; // Exp B
        }

        const double K1 = k1_ratio * exp_scale * h_over_lh;
        const double mu = (x < 0.0) ? mu_up : mu_down;
        const double K2 = std::max(0.0, 1.0 - std::abs(x) / std::max(1e-6, mu * Lh));
        const double K3 = std::exp(-gamma_att * z / Lh);
        const double speed_up = K1 * K2 * K3;

        out.factor_ubicacion_s = K2 * K3;
        out.co_velocidad = (perfil.tipo == TipoOrografiaTerreno::EscarpaduraDescendente)
                               ? std::max(0.85, 1.0 - 0.5 * speed_up)
                               : (1.0 + speed_up);
        out.kzt_presion = out.co_velocidad * out.co_velocidad;
        return out;
    }

    // 2. ABNT NBR 6123 (Factor topográfico S_1 para taludes y morros)
    if (norma == NormaVientoGlobal3d::ABNT_NBR_6123_2023) {
        const double theta_deg = std::atan(phi) * (180.0 / std::numbers::pi);
        out.longitud_efectiva_le_m = Lu;
        if (theta_deg <= 3.0) {
            return out;
        }
        double delta_s1 = 0.0;
        if (theta_deg < 6.0) {
            delta_s1 = lerp_clamped(theta_deg, 3.0, 6.0, 0.0, 0.09);
        } else if (theta_deg < 17.0) {
            delta_s1 = std::max(0.0, 1.0 + (2.5 - z / H) * std::tan((theta_deg - 3.0) * std::numbers::pi / 180.0) - 1.0);
        } else if (theta_deg < 45.0) {
            delta_s1 = std::max(0.0, (2.5 - z / H) * 0.31);
        } else {
            delta_s1 = std::max(0.0, (2.5 - z / H) * 0.36);
        }
        const double decay_x = std::exp(-std::abs(x) / std::max(1.0, (x < 0.0 ? 1.5 * Lu : 2.5 * Ld)));
        out.factor_ubicacion_s = decay_x;
        out.co_velocidad = 1.0 + delta_s1 * decay_x;
        out.kzt_presion = out.co_velocidad * out.co_velocidad;
        return out;
    }

    // 3. IS 875 Part 3 (India — `ec1topografia_factor_orografia_k3_india_*`: k_3 = 1 + C * s, 1.0 <= k_3 <= 1.36)
    if (norma == NormaVientoGlobal3d::IS_875_2015_India) {
        const double Le = (phi < 0.30) ? Lu : (H / 0.30);
        out.longitud_efectiva_le_m = Le;
        const double C_is = (phi < 0.30) ? (1.2 * phi) : 0.36;
        const double s_vert = std::exp(-2.5 * z / Le);
        const double s_hor = std::exp(-std::abs(x) / std::max(1.0, 1.5 * Le));
        out.factor_ubicacion_s = s_vert * s_hor;
        out.co_velocidad = 1.0 + C_is * out.factor_ubicacion_s;
        out.kzt_presion = out.co_velocidad * out.co_velocidad;
        return out;
    }

    // 4. Eurocódigo 1 EN 1991-1-4 Anexo A.3 / CTE DB SE-AE / NV65 / CFE-NTC:
    //    L_e = L_u (0.05 <= Φ < 0.3) o L_e = H / 0.3 (Φ >= 0.3)
    //    c_o(z) = 1 + 2 * s * Φ  (si 0.05 <= Φ < 0.3)
    //    c_o(z) = 1 + 0.6 * s    (si Φ >= 0.3)
    const double Le = (phi < 0.30) ? Lu : (H / 0.30);
    out.longitud_efectiva_le_m = Le;
    const double z_le = z / Le;

    double s = 0.0;
    const bool is_cliff = (perfil.tipo == TipoOrografiaTerreno::EscarpaduraAscendente ||
                           perfil.tipo == TipoOrografiaTerreno::EscarpaduraDescendente);
    if (x <= 0.0) {
        // Barlovento (-1.5 <= x / L_u <= 0): Ec. A.4 / A.6 de EN 1991-1-4
        const double x_lu = std::clamp(x / Lu, -3.0, 0.0);
        const double A_up = 0.1552 * std::pow(z_le, 4) - 0.8575 * std::pow(z_le, 3) +
                            1.8133 * z_le * z_le - 1.9115 * z_le + 1.0124;
        const double alpha_up = is_cliff ? (2.5 * (1.0 - 0.2 * z_le)) : (3.0 * (1.0 - 0.2 * z_le));
        if (z_le <= 2.0 && x_lu >= -1.5) {
            s = std::max(0.0, A_up) * std::exp(std::max(0.5, alpha_up) * x_lu);
        }
    } else {
        // Sotavento: colinas decaen con L_d (x/L_d <= 2.0); escarpaduras mantienen aceleración más lejos (x/L_e <= 4.0)
        if (is_cliff) {
            const double x_le = x / Le;
            if (z_le <= 2.0 && x_le <= 4.0) {
                const double s_crest = std::max(0.0, 1.0 - 0.55 * z_le);
                s = s_crest * std::exp(-0.45 * x_le);
            }
        } else {
            const double x_ld = x / Ld;
            if (z_le <= 2.0 && x_ld <= 2.0) {
                const double s_crest = std::max(0.0, 1.0 - 0.65 * z_le);
                s = s_crest * std::exp(-1.35 * x_ld);
            }
        }
    }

    if (perfil.tipo == TipoOrografiaTerreno::ColinaConica3D) {
        // Colina 3D axilsimétrica: mayor alivio lateral del flujo respecto a cresta 2D infinita (~0.85 * s_2D)
        s *= 0.88;
    }

    out.factor_ubicacion_s = std::clamp(s, 0.0, 1.15);
    const double delta_co = (phi < 0.30) ? (2.0 * out.factor_ubicacion_s * phi) : (0.60 * out.factor_ubicacion_s);
    if (perfil.tipo == TipoOrografiaTerreno::EscarpaduraDescendente) {
        out.co_velocidad = std::max(0.85, 1.0 - 0.50 * delta_co);
    } else {
        out.co_velocidad = 1.0 + delta_co;
    }
    out.kzt_presion = out.co_velocidad * out.co_velocidad;
    return out;
}

double WindOrography3dEngine::calcular_presion_basica_qb_kn_m2(const ConfiguracionVientoGlobal3d& cfg) noexcept {
    const double v = std::max(5.0, cfg.velocidad_basica_vb_m_s) *
                     cfg.factor_direccional_cdir *
                     cfg.factor_estacional_cseason;
    const double rho = std::clamp(cfg.densidad_aire_kg_m3, 0.90, 1.40);
    // q_b = 0.5 * rho * v^2 (en kN/m^2 = 0.0005 * rho * v^2)
    return 0.0005 * rho * v * v;
}

PuntoPerfilPresionViento WindOrography3dEngine::evaluar_presion_punta_z(
    const ConfiguracionVientoGlobal3d& cfg,
    RumboVientoCardinal rumbo,
    double z_global_m
) noexcept {
    PuntoPerfilPresionViento pt{};
    const double z_rel = std::max(0.5, z_global_m - cfg.cota_rasante_suelo_z0_m);
    pt.z_m = z_rel;

    const auto& perf_orog = cfg.orografia_por_rumbo[static_cast<std::size_t>(rumbo)];
    const auto orog = calcular_factor_orografico(cfg.norma, cfg.grado_aspereza, perf_orog, z_rel);
    pt.co_orografia = orog.co_velocidad;
    pt.kzt_topografia = orog.kzt_presion;

    const auto rp = roughness_params(cfg.grado_aspereza);
    const double qb = calcular_presion_basica_qb_kn_m2(cfg);

    if (es_norma_familia_asce(cfg.norma)) {
        // ASCE 7-22 Tabla 26.10-1: K_z = 2.01 * (max(z, 4.6) / z_g)^(2 / alpha)
        const double z_eff = std::clamp(z_rel, 4.572, rp.zg_asce_m);
        const double Kz = 2.01 * std::pow(z_eff / rp.zg_asce_m, 2.0 / rp.alpha_asce);
        const double Kd = std::clamp(cfg.factor_direccional_cdir, 0.80, 1.0);
        const double Ke = std::clamp(cfg.factor_importancia_kw, 0.80, 1.25);
        // q_z = 0.613 * K_z * K_zt * K_d * K_e * V^2 (N/m^2) -> *1e-3 kN/m^2
        pt.ce_exposicion = Kz * orog.kzt_presion;
        pt.qp_punta_kn_m2 = 0.000613 * Kz * orog.kzt_presion * Kd * Ke *
                            cfg.velocidad_basica_vb_m_s * cfg.velocidad_basica_vb_m_s;
        return pt;
    }

    if (cfg.norma == NormaVientoGlobal3d::NV65_Francia) {
        // Règles NV65 (`frnv.dll`): q_H / q_10 = 2.5 * (H + 18) / (H + 60) * k_s
        double ks = 1.0;
        if (cfg.grado_aspereza == GradoAsperezaEntorno::GradoI_BordeMar) ks = 1.30;
        else if (cfg.grado_aspereza >= GradoAsperezaEntorno::GradoIV_UrbanaIndustrial) ks = 0.80;
        const double kh = 2.5 * (z_rel + 18.0) / (z_rel + 60.0);
        pt.ce_exposicion = kh * ks * orog.kzt_presion;
        pt.qp_punta_kn_m2 = qb * pt.ce_exposicion * cfg.factor_importancia_kw;
        return pt;
    }

    if (cfg.norma == NormaVientoGlobal3d::ABNT_NBR_6123_2023) {
        // NBR 6123: V_k = V_0 * S_1 * S_2(z) * S_3, q = 0.613 * V_k^2 (N/m^2)
        double b_nbr = 1.00, p_nbr = 0.085;
        switch (cfg.grado_aspereza) {
            case GradoAsperezaEntorno::GradoI_BordeMar:           b_nbr = 1.10; p_nbr = 0.060; break;
            case GradoAsperezaEntorno::GradoII_RuralLlano:        b_nbr = 1.00; p_nbr = 0.085; break;
            case GradoAsperezaEntorno::GradoIII_RuralAccidentado: b_nbr = 0.94; p_nbr = 0.100; break;
            case GradoAsperezaEntorno::GradoIV_UrbanaIndustrial:  b_nbr = 0.86; p_nbr = 0.120; break;
            case GradoAsperezaEntorno::GradoV_CentroGrandesCiudades: b_nbr = 0.74; p_nbr = 0.150; break;
        }
        const double S2 = b_nbr * std::pow(std::max(3.0, z_rel) / 10.0, p_nbr);
        const double Vk = cfg.velocidad_basica_vb_m_s * orog.co_velocidad * S2 * cfg.factor_importancia_kw;
        pt.ce_exposicion = (S2 * orog.co_velocidad) * (S2 * orog.co_velocidad);
        pt.qp_punta_kn_m2 = 0.000613 * Vk * Vk;
        return pt;
    }

    if (cfg.norma == NormaVientoGlobal3d::IS_875_2015_India) {
        // IS 875 Part 3: V_z = V_b * k_1 * k_2(z) * k_3(z), p_z = 0.6 * V_z^2 (N/m^2)
        double k2_10 = 1.05, alpha_is = 0.09;
        if (cfg.grado_aspereza == GradoAsperezaEntorno::GradoI_BordeMar) { k2_10 = 1.08; alpha_is = 0.07; }
        else if (cfg.grado_aspereza == GradoAsperezaEntorno::GradoIII_RuralAccidentado) { k2_10 = 0.97; alpha_is = 0.12; }
        else if (cfg.grado_aspereza >= GradoAsperezaEntorno::GradoIV_UrbanaIndustrial) { k2_10 = 0.82; alpha_is = 0.16; }
        const double k2 = k2_10 * std::pow(std::max(10.0, z_rel) / 10.0, alpha_is);
        const double Vz = cfg.velocidad_basica_vb_m_s * cfg.factor_importancia_kw * k2 * orog.co_velocidad;
        pt.ce_exposicion = k2 * k2 * orog.kzt_presion;
        pt.qp_punta_kn_m2 = 0.000600 * Vz * Vz;
        return pt;
    }

    // Eurocódigo 1 EN 1991-1-4 §4.5 / CTE DB SE-AE Anejo D / CFE-NTC:
    //   c_r(z) = k_r * ln(max(z, z_min) / z_0)
    //   I_v(z) = 1.0 / (c_o(z) * ln(max(z, z_min) / z_0))
    //   c_e(z) = [1 + 7 * I_v(z)] * c_r(z)^2 * c_o(z)^2
    const double z_eff = std::max(z_rel, rp.zmin_m);
    const double ln_z = std::max(0.5, std::log(z_eff / rp.z0_m));
    const double cr = rp.kr * ln_z;
    const double co = orog.co_velocidad;
    const double Iv = 1.0 / (co * ln_z);
    pt.ce_exposicion = (1.0 + 7.0 * Iv) * (cr * co) * (cr * co);
    pt.qp_punta_kn_m2 = qb * pt.ce_exposicion * cfg.factor_importancia_kw;
    return pt;
}

std::vector<PuntoPerfilPresionViento> WindOrography3dEngine::generar_curva_perfil_presiones(
    const ConfiguracionVientoGlobal3d& cfg,
    RumboVientoCardinal rumbo,
    double h_max_m,
    std::size_t num_puntos
) {
    const std::size_t n = std::max<std::size_t>(2, num_puntos);
    const double h_top = std::max(5.0, h_max_m);
    std::vector<PuntoPerfilPresionViento> pts;
    pts.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        const double z = cfg.cota_rasante_suelo_z0_m + h_top * (static_cast<double>(i) / static_cast<double>(n - 1));
        pts.push_back(evaluar_presion_punta_z(cfg, rumbo, z));
    }
    return pts;
}

double WindOrography3dEngine::calcular_factor_dinamico_estructural(
    const ConfiguracionVientoGlobal3d& cfg,
    RumboVientoCardinal rumbo,
    double ancho_transversal_b_m,
    double fondo_paralelo_d_m,
    double altura_h_m
) noexcept {
    if (!cfg.calcular_cscd_dinamico) {
        return std::clamp(cfg.factor_cscd_usuario, 0.70, 1.50);
    }

    const double b = std::max(2.0, ancho_transversal_b_m);
    const double d = std::max(2.0, fondo_paralelo_d_m);
    const double h = std::max(2.5, altura_h_m);
    (void)d;

    if (es_norma_familia_asce(cfg.norma)) {
        // ASCE 7-22 §26.11: Edificios rígidos (n_1 >= 1 Hz) G = 0.85; flexibles (n_1 < 1 Hz) G_f > 0.85
        const double n1 = (cfg.frecuencia_propia_hz_manual > 0.05) ? cfg.frecuencia_propia_hz_manual : (46.0 / h);
        if (n1 >= 1.0) {
            return 0.85;
        }
        const double z_bar = std::max(4.6, 0.60 * h);
        const double Iz = 0.20 * std::pow(10.0 / z_bar, 1.0 / 6.0);
        const double Lz = 152.4 * std::pow(z_bar / 10.0, 0.20);
        const double Q = std::sqrt(1.0 / (1.0 + 0.63 * std::pow((b + h) / Lz, 0.63)));
        double beta_damp = 0.015;
        if (cfg.amortiguamiento == TipoAmortiguamientoEstructural::HormigonArmado) beta_damp = 0.020;
        else if (cfg.amortiguamiento == TipoAmortiguamientoEstructural::AceroSoldadoAtornillado) beta_damp = 0.010;
        const double R = std::sqrt((1.0 / beta_damp) * 0.065);
        const double Gf = 0.925 * (1.0 + 1.7 * Iz * std::sqrt(3.4 * 3.4 * Q * Q + 3.0 * 3.0 * R * R)) /
                          (1.0 + 1.7 * 3.4 * Iz);
        return std::clamp(Gf, 0.85, 1.35);
    }

    // Eurocódigo 1 EN 1991-1-4 §6.3 + Anexo B:
    //   c_s * c_d = (1 + 2 * k_p * I_v(z_s) * sqrt(B^2 + R^2)) / (1 + 7 * I_v(z_s))
    if (h < 15.0) {
        return 1.0; // EN 1991-1-4 §6.2(1)a: edificios con h < 15 m permiten c_s*c_d <= 1.0
    }

    const auto rp = roughness_params(cfg.grado_aspereza);
    const double zs = std::max(rp.zmin_m, 0.60 * h);
    const auto& perf_orog = cfg.orografia_por_rumbo[static_cast<std::size_t>(rumbo)];
    const auto orog = calcular_factor_orografico(cfg.norma, cfg.grado_aspereza, perf_orog, zs);
    const double ln_zs = std::max(0.5, std::log(zs / rp.z0_m));
    const double Iv_zs = 1.0 / (orog.co_velocidad * ln_zs);

    // Escala integral de turbulencia L(z_s) = L_t * (z_s / z_t)^alpha_L (L_t = 300 m, z_t = 200 m)
    const double alpha_L = 0.67 + 0.05 * std::log(std::max(0.005, rp.z0_m));
    const double L_zs = 300.0 * std::pow(zs / 200.0, alpha_L);

    // Factor de respuesta cuasiestática de fondo B^2 (Ec. B.3)
    const double B2 = 1.0 / (1.0 + 0.90 * std::pow((b + h) / std::max(5.0, L_zs), 0.63));

    // Frecuencia fundamental n_1 (Ec. F.2: n_1 ≈ 46 / h) y decremento logarítmico δ (Tabla F.2)
    const double n1 = (cfg.frecuencia_propia_hz_manual > 0.05) ? cfg.frecuencia_propia_hz_manual : (46.0 / h);
    double delta_s = 0.05;
    switch (cfg.amortiguamiento) {
        case TipoAmortiguamientoEstructural::AceroSoldadoAtornillado: delta_s = 0.05; break;
        case TipoAmortiguamientoEstructural::HormigonArmado:          delta_s = 0.10; break;
        case TipoAmortiguamientoEstructural::EstructuraMixta:         delta_s = 0.08; break;
        case TipoAmortiguamientoEstructural::Madera:                  delta_s = 0.06; break;
    }
    const double vm_zs = std::max(5.0, cfg.velocidad_basica_vb_m_s * rp.kr * ln_zs * orog.co_velocidad);
    const double fL = (n1 * L_zs) / vm_zs;
    const double SL = (6.8 * fL) / std::pow(1.0 + 10.2 * fL, 5.0 / 3.0);

    const double eta_h = (4.6 * h * fL) / L_zs;
    const double eta_b = (4.6 * b * fL) / L_zs;
    auto aerodyn_R = [](double eta) noexcept -> double {
        if (eta < 1e-4) return 1.0;
        return (1.0 / eta) - (1.0 / (2.0 * eta * eta)) * (1.0 - std::exp(-2.0 * eta));
    };
    const double R2 = (std::numbers::pi * std::numbers::pi / (2.0 * delta_s)) * SL * aerodyn_R(eta_h) * aerodyn_R(eta_b);

    const double nu_freq = std::max(0.02, n1 * std::sqrt(R2 / std::max(1e-8, B2 + R2)));
    const double ln_nu_T = std::max(1.0, std::log(600.0 * nu_freq));
    const double kp = std::max(3.0, std::sqrt(2.0 * ln_nu_T) + 0.60 / std::sqrt(2.0 * ln_nu_T));

    const double cscd = (1.0 + 2.0 * kp * Iv_zs * std::sqrt(B2 + R2)) / (1.0 + 7.0 * Iv_zs);
    return std::clamp(cscd, 0.80, 1.35);
}

std::vector<core::Vec3d> WindOrography3dEngine::recortar_poligono_semiespacio_3d(
    const std::vector<core::Vec3d>& poligono,
    const core::Vec3d& origen,
    const core::Vec3d& dir_unitaria,
    double limite_max,
    bool mantener_menor_igual
) {
    if (poligono.size() < 3) return {};

    auto eval_dist = [&](const core::Vec3d& p) noexcept -> double {
        const double d = (p - origen).dot(dir_unitaria) - limite_max;
        return mantener_menor_igual ? d : -d; // <= 0 está dentro del semiespacio conservado
    };

    std::vector<core::Vec3d> out;
    out.reserve(poligono.size() + 2);
    constexpr double kEps = 1e-9;

    for (std::size_t i = 0; i < poligono.size(); ++i) {
        const core::Vec3d& A = poligono[i];
        const core::Vec3d& B = poligono[(i + 1) % poligono.size()];
        const double dA = eval_dist(A);
        const double dB = eval_dist(B);
        const bool inA = (dA <= kEps);
        const bool inB = (dB <= kEps);

        if (inA && inB) {
            out.push_back(B);
        } else if (inA && !inB) {
            const double denom = dA - dB;
            if (std::abs(denom) > 1e-15) {
                const double t = std::clamp(dA / denom, 0.0, 1.0);
                out.push_back(A + (B - A) * t);
            }
        } else if (!inA && inB) {
            const double denom = dA - dB;
            if (std::abs(denom) > 1e-15) {
                const double t = std::clamp(dA / denom, 0.0, 1.0);
                out.push_back(A + (B - A) * t);
            }
            out.push_back(B);
        }
    }

    // Limpiar vértices duplicados consecutivos generados en cortes sobre vértices exactos
    std::vector<core::Vec3d> clean;
    clean.reserve(out.size());
    for (const auto& p : out) {
        if (clean.empty() || (p - clean.back()).norm_sq() > 1e-12) {
            clean.push_back(p);
        }
    }
    if (clean.size() >= 2 && (clean.front() - clean.back()).norm_sq() <= 1e-12) {
        clean.pop_back();
    }
    if (clean.size() < 3 || polygon_area_3d(clean) < 1e-6) {
        return {};
    }
    return clean;
}

ResumenGeneracionViento3d WindOrography3dEngine::calcular_previsualizacion(
    const model::Obra& obra,
    const ConfiguracionVientoGlobal3d& cfg
) {
    ResumenGeneracionViento3d res{};
    res.envolvente_edificio = obra.bounding_box();
    if (!res.envolvente_edificio.is_valid()) {
        res.envolvente_edificio.expand({0.0, 0.0, 0.0});
        res.envolvente_edificio.expand({12.0, 18.0, 6.0});
    }

    const core::Vec3d bmin = res.envolvente_edificio.min_pt;
    const core::Vec3d bmax = res.envolvente_edificio.max_pt;
    const core::Vec3d building_center = 0.5 * (bmin + bmax);

    res.ancho_x_m = std::max(1.0, bmax.x - bmin.x);
    res.fondo_y_m = std::max(1.0, bmax.y - bmin.y);
    res.altura_coronacion_h_m = std::max(1.5, bmax.z - cfg.cota_rasante_suelo_z0_m);
    res.presion_basica_qb_kn_m2 = calcular_presion_basica_qb_kn_m2(cfg);

    // Superficies candidatas (Paños + Láminas)
    struct SurfaceItem {
        bool es_lamina{false};
        std::uint32_t id{0};
        std::vector<core::Vec3d> vertices;
    };
    std::vector<SurfaceItem> surfaces;
    if (cfg.aplicar_sobre_panyos) {
        for (const auto& pan : obra.estructura().panyos) {
            if (pan.vertices.size() >= 3) {
                surfaces.push_back({false, pan.id, pan.vertices});
            }
        }
    }
    if (cfg.aplicar_sobre_laminas) {
        for (const auto& lam : obra.estructura().laminas) {
            if (lam.vertices.size() >= 3) {
                surfaces.push_back({true, lam.id, lam.vertices});
            }
        }
    }

    // Construir lista de estados de presión interior c_pi por rumbo
    struct CpiCase {
        double cpi{0.0};
        std::string suffix;
    };
    std::vector<CpiCase> cpi_cases;
    switch (cfg.modo_cerramiento) {
        case ModoCerramientoViento3d::EdificioCerrado_SinHuecos:
        case ModoCerramientoViento3d::MarquesinaAbierta:
            cpi_cases.push_back({0.0, ""});
            break;
        case ModoCerramientoViento3d::EdificioConHuecos_MasMenosCpi:
            cpi_cases.push_back({cfg.cpi_presion_positiva, "(+cpi)"});
            cpi_cases.push_back({cfg.cpi_succion_negativa, "(-cpi)"});
            break;
        case ModoCerramientoViento3d::ParcialmenteAbierto: {
            const double c_pos = es_norma_familia_asce(cfg.norma) ? 0.55 : 0.70;
            const double c_neg = es_norma_familia_asce(cfg.norma) ? -0.55 : -0.50;
            cpi_cases.push_back({c_pos, "(+cpi,dom)"});
            cpi_cases.push_back({c_neg, "(-cpi,dom)"});
            break;
        }
    }

    const double hp_over_h = cfg.altura_peto_cubierta_hp_m / std::max(1.0, res.altura_coronacion_h_m);

    for (int r_idx = 0; r_idx < 4; ++r_idx) {
        const auto rumbo = static_cast<RumboVientoCardinal>(r_idx);
        const bool is_x_wind = (rumbo == RumboVientoCardinal::MasX_0deg || rumbo == RumboVientoCardinal::MenosX_180deg);
        const double b_cross = is_x_wind ? res.fondo_y_m : res.ancho_x_m;
        const double d_along = is_x_wind ? res.ancho_x_m : res.fondo_y_m;

        const double cscd = calcular_factor_dinamico_estructural(cfg, rumbo, b_cross, d_along, res.altura_coronacion_h_m);
        res.factor_cscd_por_rumbo[r_idx] = cscd;
        res.qp_coronacion_por_rumbo_kn_m2[r_idx] =
            evaluar_presion_punta_z(cfg, rumbo, cfg.cota_rasante_suelo_z0_m + res.altura_coronacion_h_m).qp_punta_kn_m2;

        if (!cfg.rumbos_activos[r_idx]) {
            continue;
        }

        const core::Vec3d w_dir = vector_direccion_viento(rumbo);             // Dirección de avance del viento
        const core::Vec3d cross_dir = core::Vec3d{0.0, 0.0, 1.0}.cross(w_dir); // Dirección transversal horizontal
        const core::Vec3d upwind_origin = {
            (w_dir.x >= 0.0) ? bmin.x : bmax.x,
            (w_dir.y >= 0.0) ? bmin.y : bmax.y,
            cfg.cota_rasante_suelo_z0_m
        };
        const double e_scale = std::min(b_cross, 2.0 * res.altura_coronacion_h_m);
        const double h_over_d = res.altura_coronacion_h_m / std::max(1.0, d_along);

        // Coeficientes de fachada D (barlovento) y E (sotavento) según EN 1991-1-4 Tabla 7.1
        const double cpe_D = lerp_clamped(h_over_d, 0.25, 5.0, 0.70, 0.80);
        const double cpe_E = (h_over_d <= 1.0)
                                 ? lerp_clamped(h_over_d, 0.25, 1.0, -0.30, -0.50)
                                 : lerp_clamped(h_over_d, 1.0, 5.0, -0.50, -0.70);

        for (const auto& cpi_case : cpi_cases) {
            const std::string hip_code = "V" + codigo_corto_rumbo(rumbo) + cpi_case.suffix;
            const double qp_zi = res.qp_coronacion_por_rumbo_kn_m2[r_idx]; // Presión interior de referencia en coronación

            auto emit_zone = [&](const SurfaceItem& surf,
                                 const std::vector<core::Vec3d>& subpoly,
                                 const core::Vec3d& n_out,
                                 bool es_cub,
                                 const std::string& z_lbl,
                                 double cpe_val) {
                const double area = polygon_area_3d(subpoly);
                if (area < 1e-4) return;
                const double ze = std::max(cfg.cota_rasante_suelo_z0_m + 1.0, polygon_max_z(subpoly));
                const auto p_ze = evaluar_presion_punta_z(cfg, rumbo, ze);

                double w_net = 0.0;
                if (cfg.modo_cerramiento == ModoCerramientoViento3d::MarquesinaAbierta ||
                    cfg.tipologia_cubierta == TipologiaCubiertaViento::Marquesina) {
                    w_net = p_ze.qp_punta_kn_m2 * cscd * cpe_val;
                } else {
                    // w_net > 0 significa presión neta hacia el interior del edificio (-n_out)
                    w_net = p_ze.qp_punta_kn_m2 * cscd * cpe_val - qp_zi * cpi_case.cpi;
                }
                if (std::abs(w_net) < 1e-6) return;

                ZonaSuperficialViento3d zs{};
                zs.es_lamina = surf.es_lamina;
                zs.entidad_id = surf.id;
                zs.rumbo = rumbo;
                zs.codigo_hipotesis = hip_code;
                zs.zona_normativa = z_lbl;
                zs.es_cubierta = es_cub;
                zs.poligono_3d = subpoly;
                zs.normal_exterior_unitaria = n_out;
                zs.area_zona_m2 = area;
                zs.z_referencia_m = ze - cfg.cota_rasante_suelo_z0_m;
                zs.qp_ze_kn_m2 = p_ze.qp_punta_kn_m2;
                zs.co_ze = p_ze.co_orografia;
                zs.cscd = cscd;
                zs.cpe = cpe_val;
                zs.cpi = cpi_case.cpi;
                zs.presion_neta_kn_m2 = w_net;
                res.zonas_generadas.push_back(std::move(zs));
            };

            // 1. Zonificación 3D de cada superficie (Fachadas y Cubiertas arbitrarias)
            for (const auto& surf : surfaces) {
                core::Vec3d n_out = polygon_unit_normal_3d(surf.vertices);
                const core::Vec3d cent = polygon_centroid_3d(surf.vertices);

                const bool is_roof = (std::abs(n_out.z) >= std::sin(25.0 * std::numbers::pi / 180.0));
                if (is_roof) {
                    if (n_out.z < 0.0) n_out = n_out * -1.0; // Normal exterior hacia arriba (+Z)
                } else {
                    // En paramentos verticales/subverticales, orientar normal hacia el exterior del edificio
                    const core::Vec3d from_center = {cent.x - building_center.x, cent.y - building_center.y, 0.0};
                    if (n_out.dot(from_center) < 0.0) {
                        n_out = n_out * -1.0;
                    }
                }

                if (!is_roof) {
                    // En marquesinas abiertas sin cerramientos verticales no se cargan fachadas salvo que existan petos
                    if (cfg.modo_cerramiento == ModoCerramientoViento3d::MarquesinaAbierta) {
                        continue;
                    }
                    const double cos_inc = w_dir.dot(n_out);
                    if (cos_inc < -0.35) {
                        // Fachada a Barlovento (Zona D), con división en altura si h > b_cross (EN 1991-1-4 Fig. 7.4)
                        const double proj_cos = std::abs(cos_inc);
                        const double cpe_eff = cpe_D * proj_cos;
                        if (cfg.zonificar_bordes_esquinas && res.altura_coronacion_h_m > b_cross + 0.5) {
                            const core::Vec3d z_axis{0.0, 0.0, 1.0};
                            const core::Vec3d z_orig{0.0, 0.0, cfg.cota_rasante_suelo_z0_m};
                            const double z1 = b_cross;
                            const double z2 = std::max(z1, res.altura_coronacion_h_m - b_cross);
                            emit_zone(surf, clip_polygon_slab_3d(surf.vertices, z_orig, z_axis, -100.0, z1), n_out, false, "D-inf", cpe_eff);
                            if (z2 > z1 + 0.25) {
                                emit_zone(surf, clip_polygon_slab_3d(surf.vertices, z_orig, z_axis, z1, z2), n_out, false, "D-med", cpe_eff);
                            }
                            emit_zone(surf, clip_polygon_slab_3d(surf.vertices, z_orig, z_axis, z2, res.altura_coronacion_h_m + 100.0), n_out, false, "D-sup", cpe_eff);
                        } else {
                            emit_zone(surf, surf.vertices, n_out, false, "D", cpe_eff);
                        }
                    } else if (cos_inc > 0.35) {
                        // Fachada a Sotavento (Zona E)
                        emit_zone(surf, surf.vertices, n_out, false, "E", cpe_E);
                    } else {
                        // Fachada Lateral paralela/esviada al viento: Zonas A (0..e/5), B (e/5..e), C (>e)
                        if (!cfg.zonificar_bordes_esquinas) {
                            emit_zone(surf, surf.vertices, n_out, false, "B", -0.80);
                        } else {
                            const double dA = 0.20 * e_scale;
                            const double dB = e_scale;
                            emit_zone(surf, clip_polygon_slab_3d(surf.vertices, upwind_origin, w_dir, -10.0, dA), n_out, false, "A", -1.20);
                            emit_zone(surf, clip_polygon_slab_3d(surf.vertices, upwind_origin, w_dir, dA, dB),    n_out, false, "B", -0.80);
                            emit_zone(surf, clip_polygon_slab_3d(surf.vertices, upwind_origin, w_dir, dB, d_along + 50.0), n_out, false, "C", -0.50);
                        }
                    }
                } else {
                    // Faldón de Cubierta o Marquesina (|n_z| >= sin 25°)
                    const double pitch_deg = std::acos(std::clamp(n_out.z, -1.0, 1.0)) * (180.0 / std::numbers::pi);

                    if (cfg.modo_cerramiento == ModoCerramientoViento3d::MarquesinaAbierta ||
                        cfg.tipologia_cubierta == TipologiaCubiertaViento::Marquesina) {
                        // Marquesina abierta (EN 1991-1-4 Tabla 7.6 / 7.7): presión neta según φ ∈ [0, 1]
                        const double phi_obs = std::clamp(cfg.grado_obstruccion_marquesina, 0.0, 1.0);
                        const double cp_global = lerp_clamped(phi_obs, 0.0, 1.0, -0.60, -1.40) - 0.015 * pitch_deg;
                        if (!cfg.zonificar_bordes_esquinas) {
                            emit_zone(surf, surf.vertices, n_out, true, "Marq-A", cp_global);
                        } else {
                            // Zona B (bordes longitudinales ancho d/10), Zona C (bordes frontales/traseros b/10) y Zona A (interior)
                            double u_min = 1e9, u_max = -1e9, v_min = 1e9, v_max = -1e9;
                            for (const auto& pv : surf.vertices) {
                                const double u = (pv - upwind_origin).dot(w_dir);
                                const double v = (pv - upwind_origin).dot(cross_dir);
                                u_min = std::min(u_min, u); u_max = std::max(u_max, u);
                                v_min = std::min(v_min, v); v_max = std::max(v_max, v);
                            }
                            const double du = std::max(0.20, 0.10 * (u_max - u_min));
                            emit_zone(surf, clip_polygon_slab_3d(surf.vertices, upwind_origin, w_dir, u_min - 1.0, u_min + du), n_out, true, "Marq-B", cp_global * 1.45);
                            emit_zone(surf, clip_polygon_slab_3d(surf.vertices, upwind_origin, w_dir, u_min + du, u_max - du),  n_out, true, "Marq-A", cp_global);
                            emit_zone(surf, clip_polygon_slab_3d(surf.vertices, upwind_origin, w_dir, u_max - du, u_max + 1.0), n_out, true, "Marq-C", cp_global * 1.25);
                        }
                        continue;
                    }

                    // Cubierta de edificio (plana, 1 agua, 2 aguas, 4 aguas, diente de sierra o bóveda)
                    const auto rc = roof_cpe_table(pitch_deg, hp_over_h);
                    const core::Vec3d n_horiz = {n_out.x, n_out.y, 0.0};
                    const double slope_dot_wind = (n_horiz.norm_sq() > 1e-6) ? w_dir.dot(n_horiz.normalized()) : -1.0;
                    const bool is_leeward_slope = (pitch_deg >= 5.0 && slope_dot_wind > 0.25);

                    // Extensión del propio faldón en coordenadas (u = avance viento, v = transversal)
                    double u_min = 1e9, u_max = -1e9, v_min = 1e9, v_max = -1e9;
                    for (const auto& pv : surf.vertices) {
                        const double u = (pv - upwind_origin).dot(w_dir);
                        const double v = (pv - upwind_origin).dot(cross_dir);
                        u_min = std::min(u_min, u); u_max = std::max(u_max, u);
                        v_min = std::min(v_min, v); v_max = std::max(v_max, v);
                    }
                    // Reducción diente de sierra en vanos interiores (EN 1991-1-4 §7.2.7: 2.º vano *0.85, >=3.º *0.75)
                    double sawtooth_factor = 1.0;
                    if (cfg.tipologia_cubierta == TipologiaCubiertaViento::DienteDeSierra && u_min > 0.25 * d_along) {
                        sawtooth_factor = (u_min > 0.55 * d_along) ? 0.75 : 0.85;
                    }

                    if (!cfg.zonificar_bordes_esquinas) {
                        emit_zone(surf, surf.vertices, n_out, true, is_leeward_slope ? "I" : "H",
                                  (is_leeward_slope ? rc.cpe_I : rc.cpe_H) * sawtooth_factor);
                    } else if (!is_leeward_slope) {
                        // Faldón de barlovento o plano: banda frontal de alero [u_min, u_min + e/10] subdividida en F (esquinas e/4) + G (centro), resto H
                        const double strip_depth = std::min(0.45 * (u_max - u_min), std::max(0.25, 0.10 * e_scale));
                        const double corner_len = std::min(0.40 * (v_max - v_min), std::max(0.30, 0.25 * e_scale));

                        const auto front_strip = clip_polygon_slab_3d(surf.vertices, upwind_origin, w_dir, u_min - 1.0, u_min + strip_depth);
                        const auto main_H      = clip_polygon_slab_3d(surf.vertices, upwind_origin, w_dir, u_min + strip_depth, u_max + 1.0);

                        if (!front_strip.empty()) {
                            emit_zone(surf, clip_polygon_slab_3d(front_strip, upwind_origin, cross_dir, v_min - 1.0, v_min + corner_len),
                                      n_out, true, "F", rc.cpe_F * sawtooth_factor);
                            emit_zone(surf, clip_polygon_slab_3d(front_strip, upwind_origin, cross_dir, v_min + corner_len, v_max - corner_len),
                                      n_out, true, "G", rc.cpe_G * sawtooth_factor);
                            emit_zone(surf, clip_polygon_slab_3d(front_strip, upwind_origin, cross_dir, v_max - corner_len, v_max + 1.0),
                                      n_out, true, "F", rc.cpe_F * sawtooth_factor);
                        }
                        if (!main_H.empty()) {
                            emit_zone(surf, main_H, n_out, true, "H", rc.cpe_H * sawtooth_factor);
                        }
                    } else {
                        // Faldón de sotavento: banda de cumbrera J [u_min, u_min + e/10] y resto del faldón I
                        const double ridge_depth = std::min(0.40 * (u_max - u_min), std::max(0.25, 0.10 * e_scale));
                        emit_zone(surf, clip_polygon_slab_3d(surf.vertices, upwind_origin, w_dir, u_min - 1.0, u_min + ridge_depth),
                                  n_out, true, "J", rc.cpe_J * sawtooth_factor);
                        emit_zone(surf, clip_polygon_slab_3d(surf.vertices, upwind_origin, w_dir, u_min + ridge_depth, u_max + 1.0),
                                  n_out, true, "I", rc.cpe_I * sawtooth_factor);
                    }
                }
            }
        }

        // 2. Cargas horizontales por planta con excentricidad accidental (`veviento_cargas_viento_en_planta`)
        if (cfg.generar_cargas_en_plantas && !obra.estructura().niveles.empty()) {
            auto niveles_ord = obra.estructura().niveles;
            std::sort(niveles_ord.begin(), niveles_ord.end(),
                      [](const model::NivelPlanta& a, const model::NivelPlanta& b) { return a.cota_z_m < b.cota_z_m; });

            const double cf_drag = cpe_D - cpe_E; // Coeficiente global de arrastre barlovento + sotavento
            const std::vector<double> ecc_signs = cfg.incluir_excentricidad_planta
                                                      ? std::vector<double>{+1.0, -1.0}
                                                      : std::vector<double>{0.0};

            for (double e_sgn : ecc_signs) {
                std::string hip_planta = "V" + codigo_corto_rumbo(rumbo);
                if (e_sgn > 0.5) hip_planta += "(+e)";
                else if (e_sgn < -0.5) hip_planta += "(-e)";

                for (std::size_t ni = 0; ni < niveles_ord.size(); ++ni) {
                    const auto& niv = niveles_ord[ni];
                    if (niv.cota_z_m <= cfg.cota_rasante_suelo_z0_m + 0.05) continue;

                    const double z_prev = (ni == 0) ? cfg.cota_rasante_suelo_z0_m : niveles_ord[ni - 1].cota_z_m;
                    const double z_next = (ni + 1 < niveles_ord.size()) ? niveles_ord[ni + 1].cota_z_m : niv.cota_z_m;
                    const double h_trib = 0.5 * (niv.cota_z_m - z_prev) + 0.5 * (z_next - niv.cota_z_m);
                    if (h_trib <= 0.05) continue;

                    const auto p_zk = evaluar_presion_punta_z(cfg, rumbo, niv.cota_z_m);
                    const double F_wk = cscd * cf_drag * p_zk.qp_punta_kn_m2 * b_cross * h_trib;
                    const double e_acc = e_sgn * cfg.excentricidad_relativa_planta * b_cross;

                    CargaVientoPlanta3d cp{};
                    cp.nivel_id = niv.id;
                    cp.nombre_nivel = niv.nombre;
                    cp.cota_z_m = niv.cota_z_m;
                    cp.altura_tributaria_m = h_trib;
                    cp.ancho_expuesto_b_m = b_cross;
                    cp.rumbo = rumbo;
                    cp.codigo_hipotesis = hip_planta;
                    cp.qp_z_kn_m2 = p_zk.qp_punta_kn_m2;
                    cp.fuerza_horizontal_kn = F_wk;
                    cp.excentricidad_m = e_acc;
                    cp.momento_torsor_mz_knm = F_wk * e_acc;
                    res.cargas_plantas.push_back(std::move(cp));
                }
            }
        }
    }

    return res;
}

ResumenGeneracionViento3d WindOrography3dEngine::aplicar_a_obra(
    model::Obra& obra,
    const ConfiguracionVientoGlobal3d& cfg
) {
    // 1. Si `reemplazar_viento_previo_3d`, eliminar hipótesis y cargas generadas previamente por este asistente (`[Viento3D]`)
    if (cfg.reemplazar_viento_previo_3d) {
        std::unordered_set<std::uint32_t> old_wind_hips;
        for (const auto& h : obra.estructura().hipotesis) {
            if (h.naturaleza == static_cast<std::uint8_t>(NaturalezaHipotesis::Viento) &&
                h.descripcion.find("[Viento3D]") != std::string::npos) {
                old_wind_hips.insert(h.id);
            }
        }
        if (!old_wind_hips.empty()) {
            auto& est = obra.estructura_mut();
            est.cargas_superficiales.erase(
                std::remove_if(est.cargas_superficiales.begin(), est.cargas_superficiales.end(),
                               [&](const model::CargaSuperficialPanyo& c) { return old_wind_hips.count(c.hipotesis_id) > 0; }),
                est.cargas_superficiales.end());
            est.cargas_laminas.erase(
                std::remove_if(est.cargas_laminas.begin(), est.cargas_laminas.end(),
                               [&](const model::CargaLamina3d& c) { return old_wind_hips.count(c.hipotesis_id) > 0; }),
                est.cargas_laminas.end());
            est.cargas_nudos.erase(
                std::remove_if(est.cargas_nudos.begin(), est.cargas_nudos.end(),
                               [&](const model::CargaPuntualNudo& c) { return old_wind_hips.count(c.hipotesis_id) > 0; }),
                est.cargas_nudos.end());
            est.cargas_lineales.erase(
                std::remove_if(est.cargas_lineales.begin(), est.cargas_lineales.end(),
                               [&](const model::CargaLinealBarra& c) { return old_wind_hips.count(c.hipotesis_id) > 0; }),
                est.cargas_lineales.end());
            est.hipotesis.erase(
                std::remove_if(est.hipotesis.begin(), est.hipotesis.end(),
                               [&](const model::HipotesisCargaObra& h) { return old_wind_hips.count(h.id) > 0; }),
                est.hipotesis.end());
        }
    }

    ResumenGeneracionViento3d res = calcular_previsualizacion(obra, cfg);

    // 2. Registrar hipótesis de viento mutuamente incompatibles (`grupo_incompatibilidad = 301`)
    constexpr std::uint32_t kGrupoIncompViento3d = 301;
    std::vector<std::pair<std::string, std::uint32_t>> hip_map;
    auto resolve_or_create_hip = [&](const std::string& code, RumboVientoCardinal rumbo) -> std::uint32_t {
        for (const auto& kv : hip_map) {
            if (kv.first == code) return kv.second;
        }
        const std::string desc = "[Viento3D] Viento " + std::string(nombre_rumbo(rumbo)) + " — " + code +
                                 " (" + std::string(nombre_norma(cfg.norma)) + ")";
        const std::uint32_t hid = obra.add_hipotesis_carga(
            code,
            desc,
            static_cast<std::uint8_t>(NaturalezaHipotesis::Viento),
            static_cast<std::uint8_t>(DisposicionHipotesis::Incompatible),
            static_cast<std::uint8_t>(CodigoCategoriaUso::G1_CubiertaConservacion),
            kGrupoIncompViento3d,
            true);
        hip_map.push_back({code, hid});
        ++res.hipotesis_viento_creadas;
        return hid;
    };

    // 3. Crear cargas superficiales zonificadas en Paños y Láminas
    auto& est_mut = obra.estructura_mut();
    for (const auto& zs : res.zonas_generadas) {
        const std::uint32_t hid = resolve_or_create_hip(zs.codigo_hipotesis, zs.rumbo);
        // Si presion_neta > 0 (presión), actúa empujando hacia dentro (-normal_exterior_unitaria);
        // si presion_neta < 0 (succión), actúa tirando hacia fuera (+normal_exterior_unitaria) con magnitud positiva |w_net|.
        const double mag_kn_m2 = std::abs(zs.presion_neta_kn_m2);
        const core::Vec3d dir_carga = (zs.presion_neta_kn_m2 >= 0.0)
                                          ? (zs.normal_exterior_unitaria * -1.0)
                                          : zs.normal_exterior_unitaria;

        if (!zs.es_lamina) {
            model::CargaSuperficialPanyo cs{};
            cs.id = est_mut.next_carga_sup_id++;
            cs.panyo_id = zs.entidad_id;
            cs.hipotesis_id = hid;
            cs.valor_kn_m2 = mag_kn_m2;
            cs.direccion = dir_carga;
            cs.en_ejes_locales_panyo = false;
            cs.sistema_ejes = model::SistemaEjesCarga::Generales;
            cs.ambito = model::AmbitoCargaSuperficial::PoligonalEnZona;
            cs.poligono_zona = zs.poligono_3d;
            cs.descripcion_zona = "Viento Zona " + zs.zona_normativa + " (" + zs.codigo_hipotesis + ")";
            est_mut.cargas_superficiales.push_back(std::move(cs));
            ++res.cargas_panyos_creadas;
        } else {
            model::CargaLamina3d cl{};
            cl.lamina_id = zs.entidad_id;
            cl.hipotesis_id = hid;
            cl.tipo = model::TipoCargaLamina::SuperficialSubpoligono;
            cl.sistema_ejes = model::SistemaEjesCarga::Generales;
            cl.valor_kn_m2_o_kn = mag_kn_m2;
            cl.direccion = dir_carga;
            cl.subpoligono = zs.poligono_3d;
            obra.add_carga_lamina(cl);
            ++res.cargas_laminas_creadas;
        }
    }

    // 4. Crear fuerzas y momentos torsores por planta sobre los nudos de cada nivel
    for (const auto& cp : res.cargas_plantas) {
        const std::uint32_t hid = resolve_or_create_hip(cp.codigo_hipotesis, cp.rumbo);
        const core::Vec3d w_dir = vector_direccion_viento(cp.rumbo);

        // Recopilar nudos situados en la cota Z de la planta (±0.25 m)
        std::vector<std::uint32_t> nudos_planta;
        for (const auto& n : obra.estructura().nudos) {
            if (std::abs(n.pos.z - cp.cota_z_m) <= 0.25 &&
                n.vinc_ext == model::VinculacionExterior::Libre) {
                nudos_planta.push_back(n.id);
            }
        }
        if (nudos_planta.empty()) {
            for (const auto& n : obra.estructura().nudos) {
                if (std::abs(n.pos.z - cp.cota_z_m) <= 0.25) {
                    nudos_planta.push_back(n.id);
                }
            }
        }
        if (nudos_planta.empty()) continue;

        const double inv_k = 1.0 / static_cast<double>(nudos_planta.size());
        const core::Vec3d f_per_node = w_dir * (cp.fuerza_horizontal_kn * inv_k);
        const core::Vec3d m_per_node = {0.0, 0.0, cp.momento_torsor_mz_knm * inv_k};
        for (std::uint32_t nid : nudos_planta) {
            obra.add_carga_puntual_nudo(nid, hid, f_per_node, m_per_node);
            ++res.cargas_nudos_planta_creadas;
        }
    }

    // 5. Sincronizar el reparto exacto de todos los paños a las barras portantes en equilibrio estático
    if (res.cargas_panyos_creadas > 0) {
        obra.actualizar_reparto_cargas_panyos_a_barras();
    }

    // Sincronizar también DatosGeneralesObra y activar primera hipótesis de viento en vista 3D si se creó alguna
    if (!hip_map.empty()) {
        obra.estructura_mut().config_vis_cargas.hipotesis_activa_vista_id = hip_map.front().second;
    }

    return res;
}

std::string WindOrography3dEngine::generar_listado_justificativo(
    const model::Obra& obra,
    const ConfiguracionVientoGlobal3d& cfg,
    const ResumenGeneracionViento3d& resumen
) {
    std::ostringstream os;
    os << std::fixed << std::setprecision(3);
    os << "================================================================================\n";
    os << "JUSTIFICACION NORMATIVA DE LA ACCION DEL VIENTO 3D Y EFECTOS OROGRAFICOS\n";
    os << "Obra: " << obra.datos_generales().clave << " - " << obra.datos_generales().descripcion << "\n";
    os << "Normativa activa: " << nombre_norma(cfg.norma) << "\n";
    os << "================================================================================\n\n";

    os << "1. PARAMETROS GENERALES Y ENVOLVENTE GEOMETRICA 3D\n";
    os << "   - Velocidad basica del viento v_b      : " << cfg.velocidad_basica_vb_m_s << " m/s\n";
    os << "   - Presion dinamica basica q_b          : " << resumen.presion_basica_qb_kn_m2 << " kN/m^2\n";
    os << "   - Categoria de aspereza / exposicion   : Grado " << (static_cast<int>(cfg.grado_aspereza) + 1) << "\n";
    os << "   - Modo de cerramiento / huecos         : " << nombre_cerramiento(cfg.modo_cerramiento) << "\n";
    os << "   - Dimensiones globales (B_x x D_y x H) : " << resumen.ancho_x_m << " m x "
       << resumen.fondo_y_m << " m x " << resumen.altura_coronacion_h_m << " m\n\n";

    os << "2. EFECTOS OROGRAFICOS DIRECCIONALES Y FACTOR DINAMICO ESTRUCTURAL (vientoorog.dll)\n";
    for (int r = 0; r < 4; ++r) {
        const auto rumbo = static_cast<RumboVientoCardinal>(r);
        const auto& porog = cfg.orografia_por_rumbo[r];
        const auto orog_h = calcular_factor_orografico(cfg.norma, cfg.grado_aspereza, porog, resumen.altura_coronacion_h_m);
        os << "   * Rumbo " << nombre_rumbo(rumbo) << " [" << (cfg.rumbos_activos[r] ? "ACTIVO" : "INACTIVO") << "]\n";
        os << "     Orografia: " << nombre_orografia(porog.tipo);
        if (porog.tipo != TipoOrografiaTerreno::TerrenoLlano) {
            os << " (H=" << porog.altura_cresta_h_m << " m, Lu=" << porog.longitud_barlovento_lu_m
               << " m, x=" << porog.distancia_edificio_x_m << " m)";
        }
        os << "\n";
        os << "     c_o(H) = " << orog_h.co_velocidad
           << " | K_zt(H) = " << orog_h.kzt_presion
           << " | c_s*c_d / G = " << resumen.factor_cscd_por_rumbo[r]
           << " | q_p(H) = " << resumen.qp_coronacion_por_rumbo_kn_m2[r] << " kN/m^2\n";
    }

    os << "\n3. RESUMEN DE ZONIFICACION SUPERFICIAL 3D GENERADA (A-E Fachadas / F-J Cubiertas)\n";
    os << "   - Hipotesis incompatibles creadas      : " << resumen.hipotesis_viento_creadas << "\n";
    os << "   - Zonas superficiales en Panos         : " << resumen.cargas_panyos_creadas << "\n";
    os << "   - Zonas superficiales en Laminas MEF   : " << resumen.cargas_laminas_creadas << "\n";
    os << "   - Cargas por planta con excentricidad  : " << resumen.cargas_plantas.size() << "\n\n";

    const std::size_t max_rows = std::min<std::size_t>(24, resumen.zonas_generadas.size());
    for (std::size_t i = 0; i < max_rows; ++i) {
        const auto& z = resumen.zonas_generadas[i];
        os << "   [" << (z.es_lamina ? "Lamina L" : "Pano P") << z.entidad_id << "] "
           << std::setw(12) << std::left << z.codigo_hipotesis
           << " | Zona " << std::setw(6) << z.zona_normativa
           << " | A=" << std::setw(6) << std::right << z.area_zona_m2 << " m2"
           << " | z_e=" << std::setw(5) << z.z_referencia_m << " m"
           << " | q_p=" << std::setw(5) << z.qp_ze_kn_m2
           << " | c_pe=" << std::setw(6) << z.cpe
           << " | w_net=" << std::setw(7) << z.presion_neta_kn_m2 << " kN/m2\n";
    }
    return os.str();
}

} // namespace cypeclon::codes
