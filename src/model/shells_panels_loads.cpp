#include "model/shells_panels_loads.hpp"
#include "model/obra.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace cypeclon::model {

// ============================================================================
// P-07.1: ShellElementEngine (`calcmef.dll`, `calcmallad3d.dll`, `visesf3d.dll`)
// ============================================================================

core::LocalAxes3d ShellElementEngine::calcular_ejes_locales_lamina(
    const std::vector<core::Vec3d>& vertices,
    std::uint32_t arista_eje_x_index,
    double angulo_giro_ejes_rad,
    bool invertir_eje_z
) noexcept {
    if (vertices.size() < 3) {
        return core::LocalAxes3d{};
    }

    const std::size_t n = vertices.size();
    const std::size_t idx0 = static_cast<std::size_t>(arista_eje_x_index) % n;
    const std::size_t idx1 = (idx0 + 1) % n;

    core::Vec3d ex = (vertices[idx1] - vertices[idx0]).normalized();
    if (ex.norm_sq() < 1e-12) {
        ex = {1.0, 0.0, 0.0};
    }

    // Normal de Newell al polígono 3D
    core::Vec3d normal{0.0, 0.0, 0.0};
    for (std::size_t i = 0; i < n; ++i) {
        const auto& cur = vertices[i];
        const auto& nxt = vertices[(i + 1) % n];
        normal.x += (cur.y - nxt.y) * (cur.z + nxt.z);
        normal.y += (cur.z - nxt.z) * (cur.x + nxt.x);
        normal.z += (cur.x - nxt.x) * (cur.y + nxt.y);
    }
    core::Vec3d ez = normal.normalized();
    if (ez.norm_sq() < 1e-12) {
        ez = {0.0, 0.0, 1.0};
    }
    if (invertir_eje_z) {
        ez = ez * -1.0;
    }

    core::Vec3d ey = ez.cross(ex).normalized();
    ex = ey.cross(ez).normalized();

    if (std::abs(angulo_giro_ejes_rad) > 1e-9) {
        const double c = std::cos(angulo_giro_ejes_rad);
        const double s = std::sin(angulo_giro_ejes_rad);
        const core::Vec3d ex_rot = ex * c + ey * s;
        const core::Vec3d ey_rot = ey * c - ex * s;
        ex = ex_rot.normalized();
        ey = ey_rot.normalized();
    }

    core::LocalAxes3d axes{};
    axes.origin = vertices.front();
    axes.u = ex;
    axes.v = ey;
    axes.w = ez;
    return axes;
}

double ShellElementEngine::calcular_area_poligono_3d(const std::vector<core::Vec3d>& vertices) noexcept {
    if (vertices.size() < 3) return 0.0;
    core::Vec3d sum_cross{0.0, 0.0, 0.0};
    const core::Vec3d& p0 = vertices.front();
    for (std::size_t i = 1; i + 1 < vertices.size(); ++i) {
        sum_cross = sum_cross + (vertices[i] - p0).cross(vertices[i + 1] - p0);
    }
    return 0.5 * sum_cross.norm();
}

namespace {
bool point_in_polygon_2d(const core::Vec2d& pt, const std::vector<core::Vec2d>& poly) noexcept {
    if (poly.size() < 3) return false;
    bool inside = false;
    for (std::size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) {
        const bool intersect = ((poly[i].y > pt.y) != (poly[j].y > pt.y)) &&
            (pt.x < (poly[j].x - poly[i].x) * (pt.y - poly[i].y) / ((poly[j].y - poly[i].y) + 1e-15) + poly[i].x);
        if (intersect) inside = !inside;
    }
    return inside;
}

double distance_point_to_segment_2d(const core::Vec2d& p, const core::Vec2d& a, const core::Vec2d& b) noexcept {
    const core::Vec2d ab = b - a;
    const double len_sq = ab.norm_sq();
    if (len_sq < 1e-12) return p.distance_to(a);
    const double t = std::clamp((p - a).dot(ab) / len_sq, 0.0, 1.0);
    return p.distance_to(a + ab * t);
}

double closest_param_on_segment_2d(
    const core::Vec2d& p,
    const core::Vec2d& a,
    const core::Vec2d& b,
    core::Vec2d& out_closest
) noexcept {
    const core::Vec2d ab = b - a;
    const double len_sq = ab.norm_sq();
    if (len_sq < 1e-14) {
        out_closest = a;
        return 0.0;
    }
    const double t = std::clamp((p - a).dot(ab) / len_sq, 0.0, 1.0);
    out_closest = a + ab * t;
    return t;
}

double signed_polygon_area_2d(const std::vector<core::Vec2d>& poly) noexcept {
    if (poly.size() < 3) return 0.0;
    double area2 = 0.0;
    for (std::size_t i = 0; i < poly.size(); ++i) {
        const auto& a = poly[i];
        const auto& b = poly[(i + 1) % poly.size()];
        area2 += a.x * b.y - b.x * a.y;
    }
    return 0.5 * area2;
}

double cross_2d(const core::Vec2d& a, const core::Vec2d& b) noexcept {
    return a.x * b.y - a.y * b.x;
}

bool segments_intersect_non_adjacent_2d(
    const core::Vec2d& p1,
    const core::Vec2d& p2,
    const core::Vec2d& q1,
    const core::Vec2d& q2
) noexcept {
    constexpr double kEps = 1e-9;
    const core::Vec2d r = p2 - p1;
    const core::Vec2d s = q2 - q1;
    const double rxs = cross_2d(r, s);
    const double qpxr = cross_2d(q1 - p1, r);

    if (std::abs(rxs) < kEps) {
        if (std::abs(qpxr) >= 1e-7) {
            return false;
        }
        const double r2 = r.norm_sq();
        if (r2 < kEps) return false;
        double t0 = (q1 - p1).dot(r) / r2;
        double t1 = (q2 - p1).dot(r) / r2;
        if (t0 > t1) std::swap(t0, t1);
        return std::max(0.0, t0) < std::min(1.0, t1) - 1e-6;
    }

    const double t = cross_2d(q1 - p1, s) / rxs;
    const double u = cross_2d(q1 - p1, r) / rxs;
    return (t > -1e-7 && t < 1.0 + 1e-7 && u > -1e-7 && u < 1.0 + 1e-7);
}

bool point_strictly_in_triangle_2d(
    const core::Vec2d& p,
    const core::Vec2d& a,
    const core::Vec2d& b,
    const core::Vec2d& c
) noexcept {
    const double c1 = cross_2d(b - a, p - a);
    const double c2 = cross_2d(c - b, p - b);
    const double c3 = cross_2d(a - c, p - c);
    constexpr double kTol = -1e-9;
    return (c1 >= kTol && c2 >= kTol && c3 >= kTol);
}

// Sutherland-Hodgman: recorta un polígono 2D arbitrario contra un polígono convexo orientado en sentido antihorario (CCW)
std::vector<core::Vec2d> clip_polygon_against_convex_ccw_2d(
    const std::vector<core::Vec2d>& subject_poly,
    const std::vector<core::Vec2d>& clip_convex_ccw
) {
    if (subject_poly.size() < 3 || clip_convex_ccw.size() < 3) {
        return {};
    }
    std::vector<core::Vec2d> output = subject_poly;
    for (std::size_t e = 0; e < clip_convex_ccw.size(); ++e) {
        const core::Vec2d c0 = clip_convex_ccw[e];
        const core::Vec2d c1 = clip_convex_ccw[(e + 1) % clip_convex_ccw.size()];
        const core::Vec2d edge = c1 - c0;

        auto inside = [&](const core::Vec2d& pt) noexcept -> bool {
            return cross_2d(edge, pt - c0) >= -1e-9;
        };

        auto intersect_line = [&](const core::Vec2d& s, const core::Vec2d& p) noexcept -> core::Vec2d {
            const double d_s = cross_2d(edge, s - c0);
            const double d_p = cross_2d(edge, p - c0);
            const double denom = d_s - d_p;
            if (std::abs(denom) < 1e-14) {
                return 0.5 * (s + p);
            }
            const double t = std::clamp(d_s / denom, 0.0, 1.0);
            return s + (p - s) * t;
        };

        std::vector<core::Vec2d> input = std::move(output);
        output.clear();
        if (input.empty()) break;

        core::Vec2d s = input.back();
        for (const auto& p : input) {
            if (inside(p)) {
                if (!inside(s)) {
                    output.push_back(intersect_line(s, p));
                }
                output.push_back(p);
            } else if (inside(s)) {
                output.push_back(intersect_line(s, p));
            }
            s = p;
        }
    }

    // Limpiar vértices consecutivos casi idénticos
    std::vector<core::Vec2d> cleaned;
    for (const auto& pt : output) {
        if (cleaned.empty() || cleaned.back().distance_to(pt) > 1e-7) {
            cleaned.push_back(pt);
        }
    }
    if (cleaned.size() >= 2 && cleaned.front().distance_to(cleaned.back()) <= 1e-7) {
        cleaned.pop_back();
    }
    if (cleaned.size() < 3 || std::abs(signed_polygon_area_2d(cleaned)) < 1e-10) {
        return {};
    }
    return cleaned;
}

bool is_convex_polygon_2d(const std::vector<core::Vec2d>& poly) noexcept {
    if (poly.size() < 3) return false;
    int sign = 0;
    const std::size_t n = poly.size();
    for (std::size_t i = 0; i < n; ++i) {
        const core::Vec2d e1 = poly[(i + 1) % n] - poly[i];
        const core::Vec2d e2 = poly[(i + 2) % n] - poly[(i + 1) % n];
        const double cr = cross_2d(e1, e2);
        if (std::abs(cr) > 1e-9) {
            const int cur_sign = (cr > 0.0) ? 1 : -1;
            if (sign == 0) {
                sign = cur_sign;
            } else if (sign != cur_sign) {
                return false;
            }
        }
    }
    return true;
}
} // namespace

ValidacionPoligono3d ShellElementEngine::validar_contorno_poligonal_3d(
    const std::vector<core::Vec3d>& vertices,
    double tolerancia_coplanar_m
) noexcept {
    ValidacionPoligono3d val{};
    std::vector<core::Vec3d> clean;
    clean.reserve(vertices.size());
    for (const auto& v : vertices) {
        if (clean.empty() || clean.back().distance_to(v) > 1e-5) {
            clean.push_back(v);
        }
    }
    if (clean.size() >= 2 && clean.front().distance_to(clean.back()) <= 1e-5) {
        clean.pop_back();
    }

    if (clean.size() < 3) {
        val.valido = false;
        val.mensaje = "El contorno requiere al menos 3 vértices distintos.";
        return val;
    }

    // Normal de Newell y centroide
    core::Vec3d normal{0.0, 0.0, 0.0};
    core::Vec3d centroid{0.0, 0.0, 0.0};
    const std::size_t n = clean.size();
    for (std::size_t i = 0; i < n; ++i) {
        const auto& cur = clean[i];
        const auto& nxt = clean[(i + 1) % n];
        centroid = centroid + cur;
        normal.x += (cur.y - nxt.y) * (cur.z + nxt.z);
        normal.y += (cur.z - nxt.z) * (cur.x + nxt.x);
        normal.z += (cur.x - nxt.x) * (cur.y + nxt.y);
    }
    centroid = centroid * (1.0 / static_cast<double>(n));
    const double n_len = normal.norm();
    if (n_len < 1e-7) {
        val.valido = false;
        val.area_m2 = 0.0;
        val.mensaje = "Los vértices del contorno son colineales (área nula).";
        return val;
    }

    const core::Vec3d unit_n = normal * (1.0 / n_len);
    val.plano_ajustado = core::Plane3d::from_point_and_normal(centroid, unit_n);

    double max_dev = 0.0;
    for (const auto& v : clean) {
        max_dev = std::max(max_dev, std::abs(val.plano_ajustado.signed_distance(v)));
    }
    val.desviacion_max_plano_m = max_dev;
    val.coplanar = (max_dev <= std::max(1e-5, tolerancia_coplanar_m));

    // Proyectar al plano ajustado para verificar no autointersección 2D y área exacta
    const auto axes = calcular_ejes_locales_lamina(clean);
    const core::Vec3d origin = clean.front();
    std::vector<core::Vec2d> poly2d;
    poly2d.reserve(n);
    for (const auto& v : clean) {
        const core::Vec3d rel = v - origin;
        poly2d.push_back({rel.dot(axes.u), rel.dot(axes.v)});
    }

    val.area_m2 = std::abs(signed_polygon_area_2d(poly2d));
    val.sin_autointerseccion = true;
    for (std::size_t i = 0; i < n && val.sin_autointerseccion; ++i) {
        const std::size_t i_next = (i + 1) % n;
        for (std::size_t j = i + 2; j < n; ++j) {
            const std::size_t j_next = (j + 1) % n;
            if (i == 0 && j_next == 0) {
                continue; // Aristas adyacentes en el vértice 0
            }
            if (segments_intersect_non_adjacent_2d(poly2d[i], poly2d[i_next], poly2d[j], poly2d[j_next])) {
                val.sin_autointerseccion = false;
                break;
            }
        }
    }

    if (!val.coplanar) {
        val.valido = false;
        val.mensaje = "Los vértices del polígono no son coplanares (desviación máxima = " +
                      std::to_string(max_dev) + " m).";
        return val;
    }
    if (!val.sin_autointerseccion) {
        val.valido = false;
        val.mensaje = "El contorno poligonal presenta aristas autointersecantes.";
        return val;
    }
    if (val.area_m2 < 1e-4) {
        val.valido = false;
        val.mensaje = "El área del polígono es demasiado pequeña.";
        return val;
    }

    val.valido = true;
    val.mensaje = "Contorno poligonal 3D válido.";
    return val;
}

std::vector<std::array<std::size_t, 3>> ShellElementEngine::triangular_poligono_2d(
    const std::vector<core::Vec2d>& poly_2d
) {
    std::vector<std::array<std::size_t, 3>> tris;
    const std::size_t n = poly_2d.size();
    if (n < 3) return tris;
    if (n == 3) {
        if (signed_polygon_area_2d(poly_2d) >= 0.0) {
            tris.push_back({0, 1, 2});
        } else {
            tris.push_back({0, 2, 1});
        }
        return tris;
    }

    std::vector<std::size_t> idx(n);
    const bool ccw = (signed_polygon_area_2d(poly_2d) >= 0.0);
    for (std::size_t i = 0; i < n; ++i) {
        idx[i] = ccw ? i : (n - 1 - i);
    }

    std::size_t guard = 0;
    while (idx.size() > 3 && guard++ < n * n + 16) {
        bool ear_found = false;
        const std::size_t m = idx.size();
        for (std::size_t i = 0; i < m; ++i) {
            const std::size_t i_prev = idx[(i + m - 1) % m];
            const std::size_t i_curr = idx[i];
            const std::size_t i_next = idx[(i + 1) % m];

            const core::Vec2d& a = poly_2d[i_prev];
            const core::Vec2d& b = poly_2d[i_curr];
            const core::Vec2d& c = poly_2d[i_next];

            if (cross_2d(b - a, c - b) <= 1e-11) {
                continue; // Vértice reflejo o colineal
            }

            bool any_inside = false;
            for (std::size_t k = 0; k < m; ++k) {
                const std::size_t ik = idx[k];
                if (ik == i_prev || ik == i_curr || ik == i_next) continue;
                if (point_strictly_in_triangle_2d(poly_2d[ik], a, b, c)) {
                    any_inside = true;
                    break;
                }
            }
            if (!any_inside) {
                tris.push_back({i_prev, i_curr, i_next});
                idx.erase(idx.begin() + static_cast<std::ptrdiff_t>(i));
                ear_found = true;
                break;
            }
        }
        if (!ear_found) {
            // Respaldo para vértices cuasi-colineales
            tris.push_back({idx[0], idx[1], idx[2]});
            idx.erase(idx.begin() + 1);
        }
    }
    if (idx.size() == 3) {
        tris.push_back({idx[0], idx[1], idx[2]});
    }
    return tris;
}

std::vector<std::array<core::Vec3d, 3>> ShellElementEngine::triangular_poligono_3d(
    const std::vector<core::Vec3d>& vertices_3d
) {
    std::vector<std::array<core::Vec3d, 3>> out;
    if (vertices_3d.size() < 3) return out;
    const auto axes = calcular_ejes_locales_lamina(vertices_3d);
    const core::Vec3d origin = vertices_3d.front();
    std::vector<core::Vec2d> poly2d;
    poly2d.reserve(vertices_3d.size());
    for (const auto& v : vertices_3d) {
        const core::Vec3d rel = v - origin;
        poly2d.push_back({rel.dot(axes.u), rel.dot(axes.v)});
    }
    const auto idx_tris = triangular_poligono_2d(poly2d);
    out.reserve(idx_tris.size());
    for (const auto& t : idx_tris) {
        out.push_back({vertices_3d[t[0]], vertices_3d[t[1]], vertices_3d[t[2]]});
    }
    return out;
}

bool ShellElementEngine::es_punto_interior_lamina(
    const Lamina3d& lamina,
    const core::Vec3d& punto_3d,
    double tolerancia_m
) noexcept {
    if (lamina.vertices.size() < 3) return false;
    const auto axes = calcular_ejes_locales_lamina(
        lamina.vertices, lamina.arista_eje_x_index, lamina.angulo_giro_ejes_rad, lamina.invertir_eje_z);
    const core::Vec3d origin = lamina.vertices.front();

    const core::Vec3d rel = punto_3d - origin;
    if (std::abs(rel.dot(axes.w)) > std::max(0.05, tolerancia_m * 10.0)) {
        return false;
    }

    auto to_2d = [&](const core::Vec3d& v) noexcept -> core::Vec2d {
        const core::Vec3d d = v - origin;
        return {d.dot(axes.u), d.dot(axes.v)};
    };

    const core::Vec2d pt2d = to_2d(punto_3d);
    std::vector<core::Vec2d> outer_2d;
    outer_2d.reserve(lamina.vertices.size());
    for (const auto& v : lamina.vertices) {
        outer_2d.push_back(to_2d(v));
    }

    bool in_outer = point_in_polygon_2d(pt2d, outer_2d);
    if (!in_outer) {
        // Comprobar si está sobre alguna arista exterior dentro de la tolerancia
        for (std::size_t i = 0; i < outer_2d.size(); ++i) {
            if (distance_point_to_segment_2d(pt2d, outer_2d[i], outer_2d[(i + 1) % outer_2d.size()]) <= tolerancia_m) {
                in_outer = true;
                break;
            }
        }
    }
    if (!in_outer) return false;

    // Excluir puntos estrictamente interiores a cualquier hueco de la lámina (`cm3dmalla_crea_hueco_lamina`)
    for (const auto& hueco : lamina.huecos) {
        if (hueco.vertices.size() < 3) continue;
        std::vector<core::Vec2d> hole_2d;
        hole_2d.reserve(hueco.vertices.size());
        for (const auto& hv : hueco.vertices) {
            hole_2d.push_back(to_2d(hv));
        }
        if (point_in_polygon_2d(pt2d, hole_2d)) {
            return false;
        }
    }
    return true;
}

MallaLamina3d ShellElementEngine::generar_mallado_lamina(
    const Lamina3d& lamina,
    double tamano_max_elemento_m
) {
    MallaLamina3d malla{};
    const double h_elem = std::max(0.10, tamano_max_elemento_m);
    malla.tamano_max_elemento_m = h_elem;

    if (lamina.vertices.size() < 3) {
        return malla;
    }

    const auto axes = calcular_ejes_locales_lamina(
        lamina.vertices, lamina.arista_eje_x_index, lamina.angulo_giro_ejes_rad, lamina.invertir_eje_z);
    const core::Vec3d origin = lamina.vertices.front();

    auto to_2d = [&](const core::Vec3d& v) noexcept -> core::Vec2d {
        const core::Vec3d d = v - origin;
        return {d.dot(axes.u), d.dot(axes.v)};
    };
    auto to_3d = [&](double u, double v) noexcept -> core::Vec3d {
        return origin + axes.u * u + axes.v * v;
    };

    std::vector<core::Vec2d> outer_2d;
    core::BBox2d box2d;
    for (const auto& v : lamina.vertices) {
        const core::Vec2d p2 = to_2d(v);
        outer_2d.push_back(p2);
        box2d.expand(p2);
    }

    const double width_u = std::max(0.10, box2d.max_pt.x - box2d.min_pt.x);
    const double height_v = std::max(0.10, box2d.max_pt.y - box2d.min_pt.y);
    const int nx = std::clamp(static_cast<int>(std::ceil(width_u / h_elem)), 1, 80);
    const int ny = std::clamp(static_cast<int>(std::ceil(height_v / h_elem)), 1, 80);
    const double du = width_u / static_cast<double>(nx);
    const double dv = height_v / static_cast<double>(ny);

    std::vector<std::uint32_t> grid_node_ids(static_cast<std::size_t>((nx + 1) * (ny + 1)), 0);

    auto get_or_create_node = [&](int ix, int iy) -> std::uint32_t {
        const std::size_t idx = static_cast<std::size_t>(iy * (nx + 1) + ix);
        if (grid_node_ids[idx] != 0) {
            return grid_node_ids[idx];
        }
        const double u = box2d.min_pt.x + static_cast<double>(ix) * du;
        const double v = box2d.min_pt.y + static_cast<double>(iy) * dv;
        const core::Vec2d p2{u, v};

        std::int32_t edge_idx = -1;
        for (std::size_t e = 0; e < outer_2d.size(); ++e) {
            if (distance_point_to_segment_2d(p2, outer_2d[e], outer_2d[(e + 1) % outer_2d.size()]) <= 0.15 * h_elem) {
                edge_idx = static_cast<std::int32_t>(e);
                break;
            }
        }

        const std::uint32_t nid = static_cast<std::uint32_t>(malla.nodos.size() + 1);
        malla.nodos.push_back(NodoMallaLamina{
            nid,
            to_3d(u, v),
            edge_idx >= 0,
            edge_idx
        });
        grid_node_ids[idx] = nid;
        return nid;
    };

    std::uint32_t tid = 1;
    for (int iy = 0; iy < ny; ++iy) {
        for (int ix = 0; ix < nx; ++ix) {
            const double u0 = box2d.min_pt.x + ix * du;
            const double v0 = box2d.min_pt.y + iy * dv;
            const double u1 = u0 + du;
            const double v1 = v0 + dv;

            // Triángulo 1: (ix, iy) -> (ix+1, iy) -> (ix+1, iy+1)
            const core::Vec3d c1_3d = to_3d((u0 + u1 + u1) / 3.0, (v0 + v0 + v1) / 3.0);
            if (es_punto_interior_lamina(lamina, c1_3d, 1e-4)) {
                const auto n_a = get_or_create_node(ix, iy);
                const auto n_b = get_or_create_node(ix + 1, iy);
                const auto n_c = get_or_create_node(ix + 1, iy + 1);
                const double area = 0.5 * du * dv;
                malla.triangulos.push_back(TrianguloMefLamina{tid++, {n_a, n_b, n_c}, area, c1_3d});
                malla.area_total_mallada_m2 += area;
            }

            // Triángulo 2: (ix, iy) -> (ix+1, iy+1) -> (ix, iy+1)
            const core::Vec3d c2_3d = to_3d((u0 + u1 + u0) / 3.0, (v0 + v1 + v1) / 3.0);
            if (es_punto_interior_lamina(lamina, c2_3d, 1e-4)) {
                const auto n_a = get_or_create_node(ix, iy);
                const auto n_c = get_or_create_node(ix + 1, iy + 1);
                const auto n_d = get_or_create_node(ix, iy + 1);
                const double area = 0.5 * du * dv;
                malla.triangulos.push_back(TrianguloMefLamina{tid++, {n_a, n_c, n_d}, area, c2_3d});
                malla.area_total_mallada_m2 += area;
            }
        }
    }

    return malla;
}

EsfuerzosUnitariosLamina ShellElementEngine::transformar_esfuerzos_lamina(
    const EsfuerzosUnitariosLamina& esf,
    double angulo_rotacion_rad
) noexcept {
    const double c = std::cos(angulo_rotacion_rad);
    const double s = std::sin(angulo_rotacion_rad);
    const double c2 = c * c;
    const double s2 = s * s;
    const double cs = c * s;

    EsfuerzosUnitariosLamina out{};
    out.nx_kn_m = esf.nx_kn_m * c2 + esf.ny_kn_m * s2 + 2.0 * esf.nxy_kn_m * cs;
    out.ny_kn_m = esf.nx_kn_m * s2 + esf.ny_kn_m * c2 - 2.0 * esf.nxy_kn_m * cs;
    out.nxy_kn_m = (esf.ny_kn_m - esf.nx_kn_m) * cs + esf.nxy_kn_m * (c2 - s2);

    out.mx_knm_m = esf.mx_knm_m * c2 + esf.my_knm_m * s2 + 2.0 * esf.mxy_knm_m * cs;
    out.my_knm_m = esf.mx_knm_m * s2 + esf.my_knm_m * c2 - 2.0 * esf.mxy_knm_m * cs;
    out.mxy_knm_m = (esf.my_knm_m - esf.mx_knm_m) * cs + esf.mxy_knm_m * (c2 - s2);

    out.qx_kn_m = esf.qx_kn_m * c + esf.qy_kn_m * s;
    out.qy_kn_m = -esf.qx_kn_m * s + esf.qy_kn_m * c;
    return out;
}

double ShellElementEngine::calcular_tension_von_mises_mpa(
    const EsfuerzosUnitariosLamina& esf,
    double espesor_m,
    int cara_z
) noexcept {
    const double h = std::max(0.005, espesor_m);
    const double sign_z = (cara_z > 0) ? 1.0 : ((cara_z < 0) ? -1.0 : 0.0);

    // Conversión de kN/m a MPa (MN/m^2 = kN/m^2 * 1e-3)
    const double sx_mpa = (esf.nx_kn_m / h + sign_z * (6.0 * esf.mx_knm_m) / (h * h)) * 1.0e-3;
    const double sy_mpa = (esf.ny_kn_m / h + sign_z * (6.0 * esf.my_knm_m) / (h * h)) * 1.0e-3;
    const double txy_mpa = (esf.nxy_kn_m / h + sign_z * (6.0 * esf.mxy_knm_m) / (h * h)) * 1.0e-3;

    return std::sqrt(std::max(0.0, sx_mpa * sx_mpa - sx_mpa * sy_mpa + sy_mpa * sy_mpa + 3.0 * txy_mpa * txy_mpa));
}

EsfuerzosIntegradosBanda ShellElementEngine::integrar_esfuerzos_en_banda(
    const EsfuerzosUnitariosLamina& esf_en_punto,
    const BandaIntegracionLamina& banda
) noexcept {
    const double b_tot = std::max(0.01, banda.ancho_total_m());
    EsfuerzosIntegradosBanda res{};
    res.axil_n_kn = esf_en_punto.nx_kn_m * b_tot;
    res.cortante_vy_kn = esf_en_punto.nxy_kn_m * b_tot;
    res.cortante_vz_kn = esf_en_punto.qx_kn_m * b_tot;
    res.torsor_mt_knm = 2.0 * esf_en_punto.mxy_knm_m * b_tot;
    res.flector_my_knm = esf_en_punto.mx_knm_m * b_tot;
    res.flector_mz_knm = (esf_en_punto.nx_kn_m * (banda.ancho_derecho_m - banda.ancho_izquierdo_m) * 0.5) * b_tot;
    return res;
}

CuantiasArmadoLamina ShellElementEngine::calcular_cuantias_wood_armer(
    const EsfuerzosUnitariosLamina& esf,
    double espesor_m,
    double recubrimiento_m,
    double fcd_mpa,
    double fyd_mpa
) noexcept {
    (void)fcd_mpa;
    CuantiasArmadoLamina res{};
    const double h_m = std::max(0.08, espesor_m);
    const double d_m = std::max(0.05, h_m - recubrimiento_m);
    const double z_m = 0.9 * d_m;

    // Momentos de diseño de Wood-Armer en caras inferior (+M) y superior (-M)
    const double mx_inf = std::max(0.0, esf.mx_knm_m + std::abs(esf.mxy_knm_m));
    const double my_inf = std::max(0.0, esf.my_knm_m + std::abs(esf.mxy_knm_m));
    const double mx_sup = std::max(0.0, -esf.mx_knm_m + std::abs(esf.mxy_knm_m));
    const double my_sup = std::max(0.0, -esf.my_knm_m + std::abs(esf.mxy_knm_m));

    // Tracción membranal concomitante en cada cara
    const double nx_trac = std::max(0.0, esf.nx_kn_m + std::abs(esf.nxy_kn_m));
    const double ny_trac = std::max(0.0, esf.ny_kn_m + std::abs(esf.nxy_kn_m));

    // Cuantía geométrica mínima por cara según EC2 / Código Estructural (0.0009 * Ac en losas)
    const double as_min_cara_cm2_m = 0.0009 * (h_m * 100.0) * 100.0;

    auto calc_as_cm2_m = [&](double m_knm_m, double n_trac_kn_m) noexcept -> double {
        const double f_tens_kn_m = (m_knm_m / z_m) + 0.5 * n_trac_kn_m;
        const double as_nec_cm2_m = (f_tens_kn_m / std::max(100.0, fyd_mpa * 1000.0)) * 1.0e4;
        return std::max(as_min_cara_cm2_m, as_nec_cm2_m);
    };

    res.asx_inf_cm2_m = calc_as_cm2_m(mx_inf, nx_trac);
    res.asy_inf_cm2_m = calc_as_cm2_m(my_inf, ny_trac);
    res.asx_sup_cm2_m = calc_as_cm2_m(mx_sup, nx_trac);
    res.asy_sup_cm2_m = calc_as_cm2_m(my_sup, ny_trac);
    res.cumple_cuantia_minima = true;
    return res;
}

// ============================================================================
// P-07.2 & P-24.1 (A-064): PanelLoadDistributionEngine (`panyos3d.dll`:
// `p3dcalsup_nousar_append_cargas_lineales_a_barras_panyo`,
// `p3dcalc_carga_lineal_equivalente`, `p3dcalc_crea_puntos_banda_oblicua`)
// ============================================================================

std::vector<core::Vec3d> PanelLoadDistributionEngine::construir_puntos_banda_oblicua(
    const core::Vec3d& punto_ini_3d,
    const core::Vec3d& punto_fin_3d,
    const core::Vec3d& normal_panyo,
    double ancho_izquierdo_m,
    double ancho_derecho_m
) noexcept {
    const core::Vec3d eje = punto_fin_3d - punto_ini_3d;
    if (eje.norm_sq() < 1e-12) {
        return {};
    }
    const core::Vec3d n_unit = (normal_panyo.norm_sq() > 1e-12)
        ? normal_panyo.normalized()
        : core::Vec3d{0.0, 0.0, 1.0};
    const core::Vec3d dir_eje = eje.normalized();
    // Vector lateral izquierdo dentro del plano del paño: n x dir_eje
    core::Vec3d dir_izq = n_unit.cross(dir_eje);
    if (dir_izq.norm_sq() < 1e-12) {
        dir_izq = {-dir_eje.y, dir_eje.x, 0.0};
    }
    dir_izq = dir_izq.normalized();

    const double w_izq = std::max(0.0, ancho_izquierdo_m);
    const double w_der = std::max(0.0, ancho_derecho_m);
    if (w_izq + w_der < 1e-6) {
        return {};
    }

    // Rectángulo orientado CCW visto desde +normal_panyo
    return {
        punto_ini_3d - dir_izq * w_der,
        punto_fin_3d - dir_izq * w_der,
        punto_fin_3d + dir_izq * w_izq,
        punto_ini_3d + dir_izq * w_izq
    };
}

core::Vec3d PanelLoadDistributionEngine::resolver_vector_unitario_global_carga(
    const Panyo3d& panyo,
    const CargaSuperficialPanyo& carga
) noexcept {
    const auto axes = ShellElementEngine::calcular_ejes_locales_lamina(panyo.vertices);
    core::Vec3d d = carga.direccion;
    if (d.norm_sq() < 1e-12) {
        d = {0.0, 0.0, -1.0};
    }
    if (carga.en_ejes_locales_panyo || carga.sistema_ejes == SistemaEjesCarga::LocalesElemento) {
        // Transformar vector director local (du, dv, dw) a coordenadas globales (dw = normal al faldón/paño)
        const core::Vec3d glob = axes.u * d.x + axes.v * d.y + axes.w * d.z;
        if (glob.norm_sq() > 1e-12) {
            return glob.normalized();
        }
    }
    return d.normalized();
}

double PanelLoadDistributionEngine::evaluar_intensidad_carga_en_punto(
    const Panyo3d& panyo,
    const CargaSuperficialPanyo& carga,
    const core::Vec3d& punto_3d
) noexcept {
    if (panyo.vertices.size() < 3) {
        return carga.valor_kn_m2;
    }

    const auto axes = ShellElementEngine::calcular_ejes_locales_lamina(panyo.vertices);
    const core::Vec3d origin = panyo.vertices.front();
    const core::Vec3d rel = punto_3d - origin;
    const double u = rel.dot(axes.u);
    const double v = rel.dot(axes.v);

    double q_raw = carga.valor_kn_m2;

    const bool es_var = carga.es_variable || (carga.modo_ley_variable != ModoLeyVariableCargaSuperficial::Uniforme);
    if (es_var) {
        if (carga.modo_ley_variable == ModoLeyVariableCargaSuperficial::LinealCoeficientes) {
            if (carga.ley_en_coordenadas_globales_xy) {
                q_raw = carga.valor_kn_m2 +
                        carga.coef_lineal_a * punto_3d.x +
                        carga.coef_lineal_b * punto_3d.y +
                        carga.coef_lineal_c * punto_3d.z;
            } else {
                q_raw = carga.valor_kn_m2 +
                        carga.coef_lineal_a * u +
                        carga.coef_lineal_b * v;
            }
        } else if (carga.modo_ley_variable == ModoLeyVariableCargaSuperficial::TresPuntos &&
                   (carga.tiene_tres_puntos_referencia || panyo.vertices.size() >= 3)) {
            const auto to_uv = [&](const core::Vec3d& pt) noexcept -> core::Vec2d {
                const core::Vec3d r = pt - origin;
                return {r.dot(axes.u), r.dot(axes.v)};
            };
            const core::Vec3d ref0 = carga.tiene_tres_puntos_referencia ? carga.puntos_referencia_q[0] : panyo.vertices[0];
            const core::Vec3d ref1 = carga.tiene_tres_puntos_referencia ? carga.puntos_referencia_q[1] : panyo.vertices[1];
            const core::Vec3d ref2 = carga.tiene_tres_puntos_referencia ? carga.puntos_referencia_q[2] : panyo.vertices[2];
            const core::Vec2d p1 = to_uv(ref0);
            const core::Vec2d p2 = to_uv(ref1);
            const core::Vec2d p3 = to_uv(ref2);
            const double q1 = carga.valor_kn_m2;
            const double q2 = carga.valor_q2_kn_m2;
            const double q3 = carga.valor_q3_kn_m2;

            // Resolver plano q(u, v) = q1 + alpha*(u - u1) + beta*(v - v1)
            const double du2 = p2.x - p1.x, dv2 = p2.y - p1.y, dq2 = q2 - q1;
            const double du3 = p3.x - p1.x, dv3 = p3.y - p1.y, dq3 = q3 - q1;
            const double det = du2 * dv3 - dv2 * du3;
            if (std::abs(det) > 1e-10) {
                const double alpha = (dq2 * dv3 - dv2 * dq3) / det;
                const double beta  = (du2 * dq3 - dq2 * du3) / det;
                q_raw = q1 + alpha * (u - p1.x) + beta * (v - p1.y);
            } else {
                q_raw = (q1 + q2 + q3) / 3.0;
            }
        } else if (carga.ambito == AmbitoCargaSuperficial::BandaOblicua &&
                   (carga.punto_banda_b - carga.punto_banda_a).norm_sq() > 1e-10) {
            const core::Vec3d eje_b = carga.punto_banda_b - carga.punto_banda_a;
            const double len_b = eje_b.norm();
            const core::Vec3d dir_b = eje_b * (1.0 / len_b);
            if (carga.variar_transversal_banda) {
                const core::Vec3d dir_izq = axes.w.cross(dir_b).normalized();
                const double s_lat = (punto_3d - carga.punto_banda_a).dot(dir_izq);
                const double w_tot = std::max(1e-6, carga.ancho_banda_der_m + carga.ancho_banda_izq_m);
                const double tau = std::clamp((s_lat + carga.ancho_banda_der_m) / w_tot, 0.0, 1.0);
                q_raw = carga.valor_kn_m2 + (carga.valor_q2_kn_m2 - carga.valor_kn_m2) * tau;
            } else {
                const double tau = std::clamp((punto_3d - carga.punto_banda_a).dot(dir_b) / len_b, 0.0, 1.0);
                q_raw = carga.valor_kn_m2 + (carga.valor_q2_kn_m2 - carga.valor_kn_m2) * tau;
            }
        } else {
            // Variación lineal estándar entre los dos extremos perpendiculares al reparto (q1 -> q2)
            core::Vec3d dir_rep = panyo.direccion_reparto;
            dir_rep = (dir_rep - axes.w * dir_rep.dot(axes.w));
            if (dir_rep.norm_sq() < 1e-12) dir_rep = axes.u;
            else dir_rep = dir_rep.normalized();
            core::Vec3d dir_perp = axes.w.cross(dir_rep).normalized();
            if (dir_perp.norm_sq() < 1e-12) dir_perp = axes.v;

            double t_min = 1.0e9, t_max = -1.0e9;
            for (const auto& pv : panyo.vertices) {
                const double t = (pv - origin).dot(dir_perp);
                t_min = std::min(t_min, t);
                t_max = std::max(t_max, t);
            }
            const double span_t = std::max(1e-6, t_max - t_min);
            const double tau = std::clamp((rel.dot(dir_perp) - t_min) / span_t, 0.0, 1.0);
            q_raw = carga.valor_kn_m2 + (carga.valor_q2_kn_m2 - carga.valor_kn_m2) * tau;
        }
    }

    // En proyección horizontal/planta (p.ej. nieve sobre faldón inclinado), dA_proy = |n · u_dir| * dA_panyo
    if (carga.sistema_ejes == SistemaEjesCarga::ProyeccionPlanta) {
        const core::Vec3d u_glob = resolver_vector_unitario_global_carga(panyo, carga);
        const double cos_alpha = std::abs(axes.w.dot(u_glob));
        q_raw *= cos_alpha;
    }

    return q_raw;
}

namespace {
std::vector<core::Vec2d> construir_poligono_zona_2d(
    const Panyo3d& panyo,
    const CargaSuperficialPanyo& carga,
    const core::LocalAxes3d& axes,
    const core::Vec3d& origin,
    const std::vector<core::Vec2d>& panyo_2d
) {
    auto to_2d = [&](const core::Vec3d& pt) noexcept -> core::Vec2d {
        const core::Vec3d d = pt - origin;
        return {d.dot(axes.u), d.dot(axes.v)};
    };

    core::BBox2d pbox;
    for (const auto& p : panyo_2d) pbox.expand(p);
    const double pad = std::max(2.0, (pbox.max_pt - pbox.min_pt).norm());

    switch (carga.ambito) {
        case AmbitoCargaSuperficial::TodoElPanyo:
            return panyo_2d;

        case AmbitoCargaSuperficial::FranjaTodoX: {
            double v0 = pbox.min_pt.y;
            double v1 = pbox.max_pt.y;
            if (carga.tiene_limites_zona_locales && carga.v_max_zona_m > carga.v_min_zona_m + 1e-6) {
                v0 = carga.v_min_zona_m;
                v1 = carga.v_max_zona_m;
            } else if (carga.poligono_zona.size() >= 2) {
                v0 = 1e9;
                v1 = -1e9;
                for (const auto& zp : carga.poligono_zona) {
                    const double y = to_2d(zp).y;
                    v0 = std::min(v0, y);
                    v1 = std::max(v1, y);
                }
            }
            if (v1 <= v0 + 1e-6) return panyo_2d;
            return {
                {pbox.min_pt.x - pad, v0},
                {pbox.max_pt.x + pad, v0},
                {pbox.max_pt.x + pad, v1},
                {pbox.min_pt.x - pad, v1}
            };
        }

        case AmbitoCargaSuperficial::FranjaTodoY: {
            double u0 = pbox.min_pt.x;
            double u1 = pbox.max_pt.x;
            if (carga.tiene_limites_zona_locales && carga.u_max_zona_m > carga.u_min_zona_m + 1e-6) {
                u0 = carga.u_min_zona_m;
                u1 = carga.u_max_zona_m;
            } else if (carga.poligono_zona.size() >= 2) {
                u0 = 1e9;
                u1 = -1e9;
                for (const auto& zp : carga.poligono_zona) {
                    const double x = to_2d(zp).x;
                    u0 = std::min(u0, x);
                    u1 = std::max(u1, x);
                }
            }
            if (u1 <= u0 + 1e-6) return panyo_2d;
            return {
                {u0, pbox.min_pt.y - pad},
                {u1, pbox.min_pt.y - pad},
                {u1, pbox.max_pt.y + pad},
                {u0, pbox.max_pt.y + pad}
            };
        }

        case AmbitoCargaSuperficial::ZonaRectangularLocal: {
            if (carga.tiene_limites_zona_locales &&
                carga.u_max_zona_m > carga.u_min_zona_m + 1e-6 &&
                carga.v_max_zona_m > carga.v_min_zona_m + 1e-6) {
                return {
                    {carga.u_min_zona_m, carga.v_min_zona_m},
                    {carga.u_max_zona_m, carga.v_min_zona_m},
                    {carga.u_max_zona_m, carga.v_max_zona_m},
                    {carga.u_min_zona_m, carga.v_max_zona_m}
                };
            }
            return panyo_2d;
        }

        case AmbitoCargaSuperficial::BandaOblicua: {
            const auto pts3d = PanelLoadDistributionEngine::construir_puntos_banda_oblicua(
                carga.punto_banda_a,
                carga.punto_banda_b,
                axes.w,
                carga.ancho_banda_izq_m,
                carga.ancho_banda_der_m);
            if (pts3d.size() >= 3) {
                std::vector<core::Vec2d> z2;
                z2.reserve(pts3d.size());
                for (const auto& p3 : pts3d) z2.push_back(to_2d(p3));
                return z2;
            }
            if (carga.poligono_zona.size() >= 3) {
                std::vector<core::Vec2d> z2;
                for (const auto& p3 : carga.poligono_zona) z2.push_back(to_2d(p3));
                return z2;
            }
            return panyo_2d;
        }

        case AmbitoCargaSuperficial::PoligonalEnZona: {
            if (carga.poligono_zona.size() >= 3) {
                std::vector<core::Vec2d> z2;
                z2.reserve(carga.poligono_zona.size());
                for (const auto& p3 : carga.poligono_zona) {
                    z2.push_back(to_2d(p3));
                }
                return z2;
            }
            return panyo_2d;
        }
    }
    return panyo_2d;
}
} // namespace

std::vector<core::Vec3d> PanelLoadDistributionEngine::obtener_poligono_efectivo_carga_en_panyo(
    const Panyo3d& panyo,
    const CargaSuperficialPanyo& carga
) {
    if (panyo.vertices.size() < 3) return {};
    if (carga.ambito == AmbitoCargaSuperficial::TodoElPanyo) {
        return panyo.vertices;
    }

    const auto axes = ShellElementEngine::calcular_ejes_locales_lamina(panyo.vertices);
    const core::Vec3d origin = panyo.vertices.front();
    auto to_2d = [&](const core::Vec3d& pt) noexcept -> core::Vec2d {
        const core::Vec3d d = pt - origin;
        return {d.dot(axes.u), d.dot(axes.v)};
    };
    auto to_3d = [&](const core::Vec2d& uv) noexcept -> core::Vec3d {
        return origin + axes.u * uv.x + axes.v * uv.y;
    };

    std::vector<core::Vec2d> panyo_2d;
    panyo_2d.reserve(panyo.vertices.size());
    for (const auto& v : panyo.vertices) panyo_2d.push_back(to_2d(v));

    std::vector<core::Vec2d> zona_2d = construir_poligono_zona_2d(panyo, carga, axes, origin, panyo_2d);
    if (zona_2d.size() < 3) return {};

    // Asegurar sentido CCW para Sutherland-Hodgman cuando la zona o el paño son convexos
    if (signed_polygon_area_2d(zona_2d) < 0.0) {
        std::reverse(zona_2d.begin(), zona_2d.end());
    }
    if (signed_polygon_area_2d(panyo_2d) < 0.0) {
        std::reverse(panyo_2d.begin(), panyo_2d.end());
    }

    std::vector<core::Vec2d> clipped_2d;
    if (is_convex_polygon_2d(zona_2d)) {
        clipped_2d = clip_polygon_against_convex_ccw_2d(panyo_2d, zona_2d);
    } else if (is_convex_polygon_2d(panyo_2d)) {
        clipped_2d = clip_polygon_against_convex_ccw_2d(zona_2d, panyo_2d);
    } else {
        clipped_2d = zona_2d;
    }

    std::vector<core::Vec3d> out_3d;
    out_3d.reserve(clipped_2d.size());
    for (const auto& uv : clipped_2d) {
        out_3d.push_back(to_3d(uv));
    }
    return out_3d;
}

std::vector<std::array<core::Vec3d, 3>> PanelLoadDistributionEngine::obtener_triangulos_efectivos_carga_en_panyo(
    const Panyo3d& panyo,
    const CargaSuperficialPanyo& carga
) {
    std::vector<std::array<core::Vec3d, 3>> tris_3d;
    if (panyo.vertices.size() < 3) return tris_3d;

    const auto axes = ShellElementEngine::calcular_ejes_locales_lamina(panyo.vertices);
    const core::Vec3d origin = panyo.vertices.front();
    auto to_2d = [&](const core::Vec3d& pt) noexcept -> core::Vec2d {
        const core::Vec3d d = pt - origin;
        return {d.dot(axes.u), d.dot(axes.v)};
    };
    auto to_3d = [&](const core::Vec2d& uv) noexcept -> core::Vec3d {
        return origin + axes.u * uv.x + axes.v * uv.y;
    };

    std::vector<core::Vec2d> panyo_2d;
    panyo_2d.reserve(panyo.vertices.size());
    for (const auto& v : panyo.vertices) panyo_2d.push_back(to_2d(v));

    if (carga.ambito == AmbitoCargaSuperficial::TodoElPanyo) {
        const auto p_tris = ShellElementEngine::triangular_poligono_2d(panyo_2d);
        tris_3d.reserve(p_tris.size());
        for (const auto& t : p_tris) {
            tris_3d.push_back({to_3d(panyo_2d[t[0]]), to_3d(panyo_2d[t[1]]), to_3d(panyo_2d[t[2]])});
        }
        return tris_3d;
    }

    const std::vector<core::Vec2d> zona_2d = construir_poligono_zona_2d(panyo, carga, axes, origin, panyo_2d);
    if (zona_2d.size() < 3) return tris_3d;

    const auto p_tris = ShellElementEngine::triangular_poligono_2d(panyo_2d);
    const auto z_tris = ShellElementEngine::triangular_poligono_2d(zona_2d);

    for (const auto& pt : p_tris) {
        std::vector<core::Vec2d> tri_p{panyo_2d[pt[0]], panyo_2d[pt[1]], panyo_2d[pt[2]]};
        if (signed_polygon_area_2d(tri_p) < 0.0) std::reverse(tri_p.begin(), tri_p.end());

        for (const auto& zt : z_tris) {
            std::vector<core::Vec2d> tri_z{zona_2d[zt[0]], zona_2d[zt[1]], zona_2d[zt[2]]};
            if (signed_polygon_area_2d(tri_z) < 0.0) std::reverse(tri_z.begin(), tri_z.end());

            const auto inter_poly = clip_polygon_against_convex_ccw_2d(tri_p, tri_z);
            if (inter_poly.size() < 3) continue;

            for (std::size_t k = 1; k + 1 < inter_poly.size(); ++k) {
                const core::Vec2d& a = inter_poly[0];
                const core::Vec2d& b = inter_poly[k];
                const core::Vec2d& c = inter_poly[k + 1];
                if (0.5 * std::abs(cross_2d(b - a, c - a)) > 1e-10) {
                    tris_3d.push_back({to_3d(a), to_3d(b), to_3d(c)});
                }
            }
        }
    }
    return tris_3d;
}

bool PanelLoadDistributionEngine::es_barra_candidata_portante_en_panyo(
    const Panyo3d& panyo,
    const Barra3d& b,
    const std::vector<Nudo3d>& nudos_obra,
    double tolerancia_coplanar_m
) noexcept {
    if (panyo.vertices.size() < 3 || b.es_tirante) {
        return false;
    }
    if (std::find(panyo.barras_excluidas_reparto.begin(),
                  panyo.barras_excluidas_reparto.end(),
                  b.id) != panyo.barras_excluidas_reparto.end()) {
        return false;
    }
    if (!panyo.barras_activas_reparto.empty() &&
        std::find(panyo.barras_activas_reparto.begin(),
                  panyo.barras_activas_reparto.end(),
                  b.id) == panyo.barras_activas_reparto.end()) {
        return false;
    }

    const Nudo3d* n1 = nullptr;
    const Nudo3d* n2 = nullptr;
    for (const auto& n : nudos_obra) {
        if (n.id == b.nudo_inicial_id) n1 = &n;
        if (n.id == b.nudo_final_id) n2 = &n;
    }
    if (!n1 || !n2) return false;
    if (n1->pos.distance_to(n2->pos) < 1e-5) return false;

    const auto axes = ShellElementEngine::calcular_ejes_locales_lamina(panyo.vertices);
    const core::Vec3d origin = panyo.vertices.front();

    const double z1 = std::abs((n1->pos - origin).dot(axes.w));
    const double z2 = std::abs((n2->pos - origin).dot(axes.w));
    if (z1 > tolerancia_coplanar_m || z2 > tolerancia_coplanar_m) {
        return false;
    }

    auto to_2d = [&](const core::Vec3d& pt) noexcept -> core::Vec2d {
        const core::Vec3d d = pt - origin;
        return {d.dot(axes.u), d.dot(axes.v)};
    };

    std::vector<core::Vec2d> panyo_2d;
    panyo_2d.reserve(panyo.vertices.size());
    core::BBox2d pbox;
    for (const auto& pv : panyo.vertices) {
        const core::Vec2d p2 = to_2d(pv);
        panyo_2d.push_back(p2);
        pbox.expand(p2);
    }

    const core::Vec2d a2 = to_2d(n1->pos);
    const core::Vec2d b2 = to_2d(n2->pos);

    core::BBox2d bbox_bar;
    bbox_bar.expand(a2);
    bbox_bar.expand(b2);
    if (bbox_bar.max_pt.x < pbox.min_pt.x - tolerancia_coplanar_m ||
        bbox_bar.min_pt.x > pbox.max_pt.x + tolerancia_coplanar_m ||
        bbox_bar.max_pt.y < pbox.min_pt.y - tolerancia_coplanar_m ||
        bbox_bar.min_pt.y > pbox.max_pt.y + tolerancia_coplanar_m) {
        return false;
    }

    // Verificar que al menos una parte no degenerada del segmento de barra cae dentro o sobre el borde del paño
    int samples_inside = 0;
    constexpr int kSamples = 9;
    for (int k = 0; k <= kSamples; ++k) {
        const double t = static_cast<double>(k) / static_cast<double>(kSamples);
        const core::Vec2d p = a2 + (b2 - a2) * t;
        bool in_or_edge = point_in_polygon_2d(p, panyo_2d);
        if (!in_or_edge) {
            for (std::size_t e = 0; e < panyo_2d.size(); ++e) {
                if (distance_point_to_segment_2d(p, panyo_2d[e], panyo_2d[(e + 1) % panyo_2d.size()]) <= tolerancia_coplanar_m) {
                    in_or_edge = true;
                    break;
                }
            }
        }
        if (in_or_edge) {
            ++samples_inside;
        }
    }
    if (samples_inside < 2) {
        return false;
    }

    if (panyo.tipo_reparto == TipoRepartoPanyo::Unidireccional) {
        core::Vec3d dir_rep = panyo.direccion_reparto;
        dir_rep = dir_rep - axes.w * dir_rep.dot(axes.w);
        if (dir_rep.norm_sq() < 1e-12) {
            dir_rep = axes.u;
        } else {
            dir_rep = dir_rep.normalized();
        }
        const core::Vec3d b_dir = (n2->pos - n1->pos).normalized();
        // Una barra casi paralela a la dirección de reparto no recibe ancho tributario unidireccional
        if (std::abs(b_dir.dot(dir_rep)) >= 0.985) {
            return false;
        }
    }

    return true;
}

namespace {
struct ActiveBarGeom2d {
    std::uint32_t barra_id{0};
    core::Vec3d p0_3d{};
    core::Vec3d p1_3d{};
    double len_m{0.0};
    core::Vec2d a_st{}; // Coordenadas en base (e_s, e_t)
    core::Vec2d b_st{};
    double t_min{0.0};
    double t_max{0.0};
    std::vector<double> xi_breaks;
    std::vector<double> bin_f;
    std::vector<double> bin_m_eta;

    void add_force_at_xi(double xi, double df) noexcept {
        if (std::abs(df) < 1e-16 || xi_breaks.size() < 2) return;
        const double xc = std::clamp(xi, 0.0, 1.0);
        auto it = std::upper_bound(xi_breaks.begin(), xi_breaks.end(), xc);
        std::size_t idx = 0;
        if (it == xi_breaks.begin()) {
            idx = 0;
        } else if (it == xi_breaks.end()) {
            idx = xi_breaks.size() - 2;
        } else {
            idx = static_cast<std::size_t>(std::distance(xi_breaks.begin(), it) - 1);
        }
        const double x0 = xi_breaks[idx];
        const double x1 = xi_breaks[idx + 1];
        const double dx = std::max(1e-14, x1 - x0);
        const double eta = std::clamp((xc - x0) / dx, 0.0, 1.0);
        bin_f[idx] += df;
        bin_m_eta[idx] += eta * df;
    }
};

struct SampleSupportPoint {
    std::size_t bar_idx{0};
    double xi{0.0};
    core::Vec2d pos_st{};
};

// Resuelve pesos afines exactos (sum w_k = 1, sum w_k * p_k = g) sobre hasta 3 puntos no colineales en barras activas
bool distribute_point_barycentric_fallback(
    const core::Vec2d& g_st,
    double df,
    std::vector<ActiveBarGeom2d>& bars,
    const std::vector<SampleSupportPoint>& support_samples
) noexcept {
    if (bars.empty()) return false;
    if (bars.size() == 1 || support_samples.size() < 2) {
        core::Vec2d cp{};
        const double xi = closest_param_on_segment_2d(g_st, bars[0].a_st, bars[0].b_st, cp);
        bars[0].add_force_at_xi(xi, df);
        return true;
    }

    // Buscar el triplete de puntos de apoyo con mejor condicionamiento geométrico alrededor de g_st
    std::size_t best_i = 0, best_j = 1, best_k = 2;
    double best_score = -1.0;
    bool found_tri = false;

    // Candidatos cercanos a g_st sobre cada barra + extremos de barras
    std::vector<SampleSupportPoint> cands;
    cands.reserve(bars.size() * 2 + 4);
    for (std::size_t bi = 0; bi < bars.size(); ++bi) {
        core::Vec2d cp{};
        const double xi = closest_param_on_segment_2d(g_st, bars[bi].a_st, bars[bi].b_st, cp);
        cands.push_back({bi, xi, cp});
    }
    for (const auto& sp : support_samples) {
        if (cands.size() >= 18) break;
        cands.push_back(sp);
    }

    const std::size_t nc = cands.size();
    for (std::size_t i = 0; i < nc; ++i) {
        for (std::size_t j = i + 1; j < nc; ++j) {
            for (std::size_t k = j + 1; k < nc; ++k) {
                const core::Vec2d& A = cands[i].pos_st;
                const core::Vec2d& B = cands[j].pos_st;
                const core::Vec2d& C = cands[k].pos_st;
                const double det = cross_2d(B - A, C - A);
                if (std::abs(det) < 1e-6) continue;
                const double w_b = cross_2d(g_st - A, C - A) / det;
                const double w_c = cross_2d(B - A, g_st - A) / det;
                const double w_a = 1.0 - w_b - w_c;
                const double max_abs_w = std::max({std::abs(w_a), std::abs(w_b), std::abs(w_c)});
                const double score = std::abs(det) / (1.0 + max_abs_w * max_abs_w * 10.0);
                if (!found_tri || score > best_score) {
                    found_tri = true;
                    best_score = score;
                    best_i = i;
                    best_j = j;
                    best_k = k;
                }
            }
        }
    }

    if (found_tri) {
        const auto& sA = cands[best_i];
        const auto& sB = cands[best_j];
        const auto& sC = cands[best_k];
        const double det = cross_2d(sB.pos_st - sA.pos_st, sC.pos_st - sA.pos_st);
        const double w_b = cross_2d(g_st - sA.pos_st, sC.pos_st - sA.pos_st) / det;
        const double w_c = cross_2d(sB.pos_st - sA.pos_st, g_st - sA.pos_st) / det;
        const double w_a = 1.0 - w_b - w_c;
        bars[sA.bar_idx].add_force_at_xi(sA.xi, w_a * df);
        bars[sB.bar_idx].add_force_at_xi(sB.xi, w_b * df);
        bars[sC.bar_idx].add_force_at_xi(sC.xi, w_c * df);
        return true;
    }

    // Si todas las barras son colineales, proyectar sobre la más cercana
    std::size_t best_b = 0;
    double best_xi = 0.5;
    double best_d = 1e18;
    for (std::size_t bi = 0; bi < bars.size(); ++bi) {
        core::Vec2d cp{};
        const double xi = closest_param_on_segment_2d(g_st, bars[bi].a_st, bars[bi].b_st, cp);
        const double d = g_st.distance_to(cp);
        if (d < best_d) {
            best_d = d;
            best_b = bi;
            best_xi = xi;
        }
    }
    bars[best_b].add_force_at_xi(best_xi, df);
    return true;
}

void push_unique_sorted_break(std::vector<double>& breaks, double val, double tol = 1e-5) {
    const double v = std::clamp(val, 0.0, 1.0);
    for (double ex : breaks) {
        if (std::abs(ex - v) <= tol) return;
    }
    breaks.push_back(v);
}
} // namespace

std::vector<CargaLinealBarra> PanelLoadDistributionEngine::descomponer_cargas_panyo_en_barras(
    const Panyo3d& panyo,
    const std::vector<CargaSuperficialPanyo>& cargas_panyo,
    const std::vector<Barra3d>& barras_obra,
    const std::vector<Nudo3d>& nudos_obra,
    double tolerancia_coplanar_m
) {
    std::vector<CargaLinealBarra> generadas;
    if (panyo.vertices.size() < 3 || cargas_panyo.empty()) {
        return generadas;
    }

    const auto find_nudo_local = [&](std::uint32_t nid) -> const Nudo3d* {
        for (const auto& n : nudos_obra) {
            if (n.id == nid) return &n;
        }
        return nullptr;
    };

    const auto axes = ShellElementEngine::calcular_ejes_locales_lamina(panyo.vertices);
    const core::Vec3d origin = panyo.vertices.front();

    // Base ortonormal en el plano del paño: e_s (dirección de reparto) y e_t (perpendicular en el plano)
    core::Vec3d e_s = panyo.direccion_reparto;
    e_s = e_s - axes.w * e_s.dot(axes.w);
    if (e_s.norm_sq() < 1e-12) {
        e_s = axes.u;
    } else {
        e_s = e_s.normalized();
    }
    core::Vec3d e_t = axes.w.cross(e_s).normalized();
    if (e_t.norm_sq() < 1e-12) {
        e_t = axes.v;
    }

    auto to_st = [&](const core::Vec3d& pt) noexcept -> core::Vec2d {
        const core::Vec3d rel = pt - origin;
        return {rel.dot(e_s), rel.dot(e_t)};
    };
    auto st_to_3d = [&](double s, double t) noexcept -> core::Vec3d {
        return origin + e_s * s + e_t * t;
    };

    // Recopilar barras activas candidatas
    std::vector<ActiveBarGeom2d> active_bars_template;
    for (const auto& b : barras_obra) {
        if (!es_barra_candidata_portante_en_panyo(panyo, b, nudos_obra, tolerancia_coplanar_m)) {
            continue;
        }
        const Nudo3d* n1 = find_nudo_local(b.nudo_inicial_id);
        const Nudo3d* n2 = find_nudo_local(b.nudo_final_id);
        if (!n1 || !n2) continue;

        ActiveBarGeom2d bg{};
        bg.barra_id = b.id;
        bg.p0_3d = n1->pos;
        bg.p1_3d = n2->pos;
        bg.len_m = n1->pos.distance_to(n2->pos);
        bg.a_st = to_st(n1->pos);
        bg.b_st = to_st(n2->pos);
        bg.t_min = std::min(bg.a_st.y, bg.b_st.y);
        bg.t_max = std::max(bg.a_st.y, bg.b_st.y);
        active_bars_template.push_back(std::move(bg));
    }

    if (active_bars_template.empty()) {
        return generadas;
    }

    std::vector<SampleSupportPoint> support_samples;
    for (std::size_t bi = 0; bi < active_bars_template.size(); ++bi) {
        support_samples.push_back({bi, 0.0, active_bars_template[bi].a_st});
        support_samples.push_back({bi, 0.5, 0.5 * (active_bars_template[bi].a_st + active_bars_template[bi].b_st)});
        support_samples.push_back({bi, 1.0, active_bars_template[bi].b_st});
    }

    // Procesar cada carga superficial asociada al paño
    for (const auto& csup : cargas_panyo) {
        if (csup.panyo_id != panyo.id) continue;

        const auto load_tris_3d = obtener_triangulos_efectivos_carga_en_panyo(panyo, csup);
        if (load_tris_3d.empty()) continue;

        const core::Vec3d u_glob = resolver_vector_unitario_global_carga(panyo, csup);
        std::vector<ActiveBarGeom2d> bars = active_bars_template;

        if (panyo.tipo_reparto == TipoRepartoPanyo::Unidireccional) {
            // Construir partición exacta de coordenadas t (vértices de triángulos de carga, extremos e intersecciones de barras)
            std::vector<double> t_breaks;
            for (const auto& tri : load_tris_3d) {
                for (const auto& v : tri) {
                    t_breaks.push_back(to_st(v).y);
                }
            }
            for (std::size_t i = 0; i < bars.size(); ++i) {
                t_breaks.push_back(bars[i].a_st.y);
                t_breaks.push_back(bars[i].b_st.y);
                for (std::size_t j = i + 1; j < bars.size(); ++j) {
                    const core::Vec2d r = bars[i].b_st - bars[i].a_st;
                    const core::Vec2d s = bars[j].b_st - bars[j].a_st;
                    const double rxs = cross_2d(r, s);
                    if (std::abs(rxs) > 1e-9) {
                        const double u_int = cross_2d(bars[j].a_st - bars[i].a_st, s) / rxs;
                        const double v_int = cross_2d(bars[j].a_st - bars[i].a_st, r) / rxs;
                        if (u_int >= -1e-4 && u_int <= 1.0 + 1e-4 && v_int >= -1e-4 && v_int <= 1.0 + 1e-4) {
                            t_breaks.push_back(bars[i].a_st.y + u_int * r.y);
                        }
                    }
                }
            }
            std::sort(t_breaks.begin(), t_breaks.end());
            std::vector<double> unique_t;
            for (double tv : t_breaks) {
                if (unique_t.empty() || std::abs(tv - unique_t.back()) > 1e-6) {
                    unique_t.push_back(tv);
                }
            }
            // Subdividir intervalos largos en t para capturar variación cuadrática cuando ancho y q(x,y) varían simultáneamente
            std::vector<double> refined_t;
            for (std::size_t i = 0; i + 1 < unique_t.size(); ++i) {
                const double ta = unique_t[i];
                const double tb = unique_t[i + 1];
                const int n_sub = std::clamp(static_cast<int>(std::ceil((tb - ta) / 0.50)), 1, 16);
                for (int k = 0; k < n_sub; ++k) {
                    refined_t.push_back(ta + (tb - ta) * (static_cast<double>(k) / static_cast<double>(n_sub)));
                }
            }
            if (!unique_t.empty()) refined_t.push_back(unique_t.back());

            // Configurar los intervalos xi_breaks exactos en cada barra a partir de refined_t
            for (auto& bg : bars) {
                bg.xi_breaks = {0.0, 1.0};
                const double dt_bar = bg.b_st.y - bg.a_st.y;
                if (std::abs(dt_bar) > 1e-7) {
                    for (double tv : refined_t) {
                        const double xi = (tv - bg.a_st.y) / dt_bar;
                        if (xi > 1e-5 && xi < 1.0 - 1e-5) {
                            push_unique_sorted_break(bg.xi_breaks, xi, 1e-5);
                        }
                    }
                } else {
                    for (int k = 1; k < 12; ++k) {
                        push_unique_sorted_break(bg.xi_breaks, static_cast<double>(k) / 12.0, 1e-5);
                    }
                }
                std::sort(bg.xi_breaks.begin(), bg.xi_breaks.end());
                bg.bin_f.assign(bg.xi_breaks.size() - 1, 0.0);
                bg.bin_m_eta.assign(bg.xi_breaks.size() - 1, 0.0);
            }

            // Cuadratura exacta Gauss-Legendre 3x3 sobre cada trapecio elemental [ta, tb] de cada triángulo de carga
            constexpr std::array<double, 3> kGp = {-0.77459666924148337704, 0.0, 0.77459666924148337704};
            constexpr std::array<double, 3> kGw = {0.55555555555555555556, 0.88888888888888888889, 0.55555555555555555556};

            for (const auto& tri3 : load_tris_3d) {
                std::vector<core::Vec2d> tri_st = {to_st(tri3[0]), to_st(tri3[1]), to_st(tri3[2])};
                if (signed_polygon_area_2d(tri_st) < 0.0) {
                    std::swap(tri_st[1], tri_st[2]);
                }
                const double tri_tmin = std::min({tri_st[0].y, tri_st[1].y, tri_st[2].y});
                const double tri_tmax = std::max({tri_st[0].y, tri_st[1].y, tri_st[2].y});

                for (std::size_t ti = 0; ti + 1 < refined_t.size(); ++ti) {
                    const double ta = refined_t[ti];
                    const double tb = refined_t[ti + 1];
                    if (tb <= tri_tmin + 1e-9 || ta >= tri_tmax - 1e-9) continue;
                    const double dt = tb - ta;
                    if (dt < 1e-9) continue;

                    for (int gt = 0; gt < 3; ++gt) {
                        const double t_cur = 0.5 * (ta + tb) + 0.5 * dt * kGp[gt];
                        const double wt = 0.5 * dt * kGw[gt];

                        // Intersecar la recta horizontal t = t_cur con las 3 aristas del triángulo tri_st
                        double s_left = 1e18;
                        double s_right = -1e18;
                        int hits = 0;
                        for (int e = 0; e < 3; ++e) {
                            const core::Vec2d& p1 = tri_st[e];
                            const core::Vec2d& p2 = tri_st[(e + 1) % 3];
                            if ((t_cur >= p1.y && t_cur <= p2.y) || (t_cur >= p2.y && t_cur <= p1.y)) {
                                const double dy = p2.y - p1.y;
                                if (std::abs(dy) > 1e-12) {
                                    const double s_hit = p1.x + (t_cur - p1.y) * (p2.x - p1.x) / dy;
                                    s_left = std::min(s_left, s_hit);
                                    s_right = std::max(s_right, s_hit);
                                    ++hits;
                                }
                            }
                        }
                        if (hits < 2 || s_right <= s_left + 1e-11) continue;

                        // Barras activas que cruzan t = t_cur
                        struct CrossingBar {
                            std::size_t bar_idx;
                            double s_pos;
                            double xi_bar;
                        };
                        std::vector<CrossingBar> cross_bars;
                        for (std::size_t bi = 0; bi < bars.size(); ++bi) {
                            const auto& bg = bars[bi];
                            if (t_cur < bg.t_min - 1e-5 || t_cur > bg.t_max + 1e-5) continue;
                            const double dy = bg.b_st.y - bg.a_st.y;
                            if (std::abs(dy) <= 1e-7) continue;
                            const double xi = std::clamp((t_cur - bg.a_st.y) / dy, 0.0, 1.0);
                            const double s_pos = bg.a_st.x + xi * (bg.b_st.x - bg.a_st.x);
                            cross_bars.push_back({bi, s_pos, xi});
                        }
                        std::sort(cross_bars.begin(), cross_bars.end(),
                                  [](const CrossingBar& a, const CrossingBar& b) { return a.s_pos < b.s_pos; });

                        // Dividir [s_left, s_right] en subintervalos por las posiciones s_pos de las barras portantes
                        std::vector<double> s_cuts = {s_left, s_right};
                        for (const auto& cb : cross_bars) {
                            if (cb.s_pos > s_left + 1e-9 && cb.s_pos < s_right - 1e-9) {
                                s_cuts.push_back(cb.s_pos);
                            }
                        }
                        std::sort(s_cuts.begin(), s_cuts.end());

                        for (std::size_t si = 0; si + 1 < s_cuts.size(); ++si) {
                            const double sa = s_cuts[si];
                            const double sb = s_cuts[si + 1];
                            const double ds = sb - sa;
                            if (ds < 1e-11) continue;

                            for (int gs = 0; gs < 3; ++gs) {
                                const double s_cur = 0.5 * (sa + sb) + 0.5 * ds * kGp[gs];
                                const double ws = 0.5 * ds * kGw[gs];
                                const core::Vec3d pt3 = st_to_3d(s_cur, t_cur);
                                const double q_val = evaluar_intensidad_carga_en_punto(panyo, csup, pt3);
                                const double df = q_val * ws * wt;

                                if (cross_bars.size() >= 2) {
                                    // Regla de la palanca isostática exacta sobre el vano (o voladizo extremo)
                                    std::size_t idx_a = 0;
                                    std::size_t idx_b = 1;
                                    if (s_cur <= cross_bars.front().s_pos) {
                                        idx_a = 0;
                                        idx_b = 1;
                                    } else if (s_cur >= cross_bars.back().s_pos) {
                                        idx_a = cross_bars.size() - 2;
                                        idx_b = cross_bars.size() - 1;
                                    } else {
                                        for (std::size_t cbi = 0; cbi + 1 < cross_bars.size(); ++cbi) {
                                            if (s_cur >= cross_bars[cbi].s_pos - 1e-9 &&
                                                s_cur <= cross_bars[cbi + 1].s_pos + 1e-9) {
                                                idx_a = cbi;
                                                idx_b = cbi + 1;
                                                break;
                                            }
                                        }
                                    }
                                    const double span_ab = cross_bars[idx_b].s_pos - cross_bars[idx_a].s_pos;
                                    if (std::abs(span_ab) > 1e-8) {
                                        const double alpha = (s_cur - cross_bars[idx_a].s_pos) / span_ab;
                                        bars[cross_bars[idx_a].bar_idx].add_force_at_xi(cross_bars[idx_a].xi_bar, (1.0 - alpha) * df);
                                        bars[cross_bars[idx_b].bar_idx].add_force_at_xi(cross_bars[idx_b].xi_bar, alpha * df);
                                    } else {
                                        bars[cross_bars[idx_a].bar_idx].add_force_at_xi(cross_bars[idx_a].xi_bar, 0.5 * df);
                                        bars[cross_bars[idx_b].bar_idx].add_force_at_xi(cross_bars[idx_b].xi_bar, 0.5 * df);
                                    }
                                } else {
                                    distribute_point_barycentric_fallback({s_cur, t_cur}, df, bars, support_samples);
                                }
                            }
                        }
                    }
                }
            }
        } else {
            // Modo Bidireccional / Isótropo: Diagrama de Voronoi de segmentos (bisectrices interiores) + equilibrio exacto
            for (auto& bg : bars) {
                bg.xi_breaks.clear();
                constexpr int kBinsBid = 12;
                for (int k = 0; k <= kBinsBid; ++k) {
                    bg.xi_breaks.push_back(static_cast<double>(k) / static_cast<double>(kBinsBid));
                }
                for (const auto& tri : load_tris_3d) {
                    for (const auto& v : tri) {
                        core::Vec2d cp{};
                        const double xi = closest_param_on_segment_2d(to_st(v), bg.a_st, bg.b_st, cp);
                        push_unique_sorted_break(bg.xi_breaks, xi, 1e-3);
                    }
                }
                std::sort(bg.xi_breaks.begin(), bg.xi_breaks.end());
                bg.bin_f.assign(bg.xi_breaks.size() - 1, 0.0);
                bg.bin_m_eta.assign(bg.xi_breaks.size() - 1, 0.0);
            }

            for (const auto& tri3 : load_tris_3d) {
                const core::Vec2d A = to_st(tri3[0]);
                const core::Vec2d B = to_st(tri3[1]);
                const core::Vec2d C = to_st(tri3[2]);
                const double area_macro = 0.5 * std::abs(cross_2d(B - A, C - A));
                if (area_macro < 1e-10) continue;

                const double max_edge = std::max({A.distance_to(B), B.distance_to(C), C.distance_to(A)});
                const int N_sub = std::clamp(static_cast<int>(std::ceil(max_edge / 0.20)), 8, 40);
                const double inv_n = 1.0 / static_cast<double>(N_sub);

                auto emit_subtri = [&](const core::Vec2d& v0, const core::Vec2d& v1, const core::Vec2d& v2) {
                    const double area_sub = 0.5 * std::abs(cross_2d(v1 - v0, v2 - v0));
                    if (area_sub < 1e-14) return;
                    const std::array<core::Vec2d, 3> gps = {
                        (v0 * 4.0 + v1 + v2) * (1.0 / 6.0),
                        (v0 + v1 * 4.0 + v2) * (1.0 / 6.0),
                        (v0 + v1 + v2 * 4.0) * (1.0 / 6.0)
                    };
                    const double w_gp = area_sub / 3.0;

                    for (const auto& g_st : gps) {
                        const core::Vec3d pt3 = st_to_3d(g_st.x, g_st.y);
                        const double q_val = evaluar_intensidad_carga_en_punto(panyo, csup, pt3);
                        const double df = q_val * w_gp;

                        // 1. Determinar celda tributaria de Voronoi (barra activa más próxima a g_st)
                        std::size_t primary_idx = 0;
                        double primary_xi = 0.0;
                        core::Vec2d primary_pt{};
                        double min_dist = 1e18;
                        for (std::size_t bi = 0; bi < bars.size(); ++bi) {
                            core::Vec2d cp{};
                            const double xi = closest_param_on_segment_2d(g_st, bars[bi].a_st, bars[bi].b_st, cp);
                            const double d = g_st.distance_to(cp);
                            if (d < min_dist) {
                                min_dist = d;
                                primary_idx = bi;
                                primary_xi = xi;
                                primary_pt = cp;
                            }
                        }

                        if (min_dist < 1e-8) {
                            bars[primary_idx].add_force_at_xi(primary_xi, df);
                            continue;
                        }

                        // 2. Rayo desde primary_pt pasando por g_st hacia la barra activa opuesta (conservación exacta de momentos)
                        const core::Vec2d ray_dir = (g_st - primary_pt) * (1.0 / min_dist);
                        bool hit_opp = false;
                        double best_t_ray = 1e18;
                        std::size_t opp_idx = 0;
                        double opp_xi = 0.0;

                        for (std::size_t bi = 0; bi < bars.size(); ++bi) {
                            if (bi == primary_idx) continue;
                            const core::Vec2d seg = bars[bi].b_st - bars[bi].a_st;
                            const double denom = cross_2d(ray_dir, seg);
                            if (std::abs(denom) < 1e-10) continue;
                            const core::Vec2d diff = bars[bi].a_st - primary_pt;
                            const double t_ray = cross_2d(diff, seg) / denom;
                            const double u_seg = cross_2d(diff, ray_dir) / denom;
                            if (t_ray >= min_dist - 1e-7 && u_seg >= -1e-6 && u_seg <= 1.0 + 1e-6) {
                                if (t_ray < best_t_ray) {
                                    best_t_ray = t_ray;
                                    opp_idx = bi;
                                    opp_xi = std::clamp(u_seg, 0.0, 1.0);
                                    hit_opp = true;
                                }
                            }
                        }

                        if (hit_opp && best_t_ray > 1e-8) {
                            const double alpha = std::clamp(min_dist / best_t_ray, 0.0, 1.0);
                            bars[primary_idx].add_force_at_xi(primary_xi, (1.0 - alpha) * df);
                            bars[opp_idx].add_force_at_xi(opp_xi, alpha * df);
                        } else {
                            distribute_point_barycentric_fallback(g_st, df, bars, support_samples);
                        }
                    }
                };

                // Malla baricéntrica regular N_sub x N_sub dentro del macro-triángulo (A, B, C)
                auto bary_pt = [&](int i, int j) noexcept -> core::Vec2d {
                    const double u_b = static_cast<double>(i) * inv_n;
                    const double v_b = static_cast<double>(j) * inv_n;
                    return A * (1.0 - u_b - v_b) + B * u_b + C * v_b;
                };
                for (int i = 0; i < N_sub; ++i) {
                    for (int j = 0; j < N_sub - i; ++j) {
                        const core::Vec2d p00 = bary_pt(i, j);
                        const core::Vec2d p10 = bary_pt(i + 1, j);
                        const core::Vec2d p01 = bary_pt(i, j + 1);
                        emit_subtri(p00, p10, p01);
                        if (i + j + 1 < N_sub) {
                            const core::Vec2d p11 = bary_pt(i + 1, j + 1);
                            emit_subtri(p10, p11, p01);
                        }
                    }
                }
            }
        }

        // Convertir los intervalos cargados de cada barra en tramos trapezoidales exactos y fusionar tramos colineales
        for (const auto& bg : bars) {
            struct RawSeg {
                double x0;
                double x1;
                double q0;
                double q1;
            };
            std::vector<RawSeg> raw_segs;
            for (std::size_t r = 0; r < bg.bin_f.size(); ++r) {
                const double F_bin = bg.bin_f[r];
                const double M_bin = bg.bin_m_eta[r];
                if (std::abs(F_bin) < 1e-10 && std::abs(M_bin) < 1e-10) {
                    continue;
                }
                const double x0 = bg.xi_breaks[r];
                const double x1 = bg.xi_breaks[r + 1];
                const double dL = (x1 - x0) * bg.len_m;
                if (dL < 1e-8) continue;

                const double q0 = (4.0 * F_bin - 6.0 * M_bin) / dL;
                const double q1 = (6.0 * M_bin - 2.0 * F_bin) / dL;
                raw_segs.push_back({x0, x1, q0, q1});
            }

            // Fusionar tramos contiguos que comparten pendiente lineal y continuidad en el punto de unión
            std::vector<RawSeg> merged;
            for (const auto& seg : raw_segs) {
                if (!merged.empty()) {
                    auto& prev = merged.back();
                    if (std::abs(seg.x0 - prev.x1) <= 1e-6) {
                        const double scale_q = std::max({1.0, std::abs(prev.q1), std::abs(seg.q0)});
                        if (std::abs(prev.q1 - seg.q0) <= 1e-8 * scale_q) {
                            const double slope_prev = (prev.q1 - prev.q0) / std::max(1e-9, prev.x1 - prev.x0);
                            const double slope_curr = (seg.q1 - seg.q0) / std::max(1e-9, seg.x1 - seg.x0);
                            const double scale_s = std::max({1.0, std::abs(slope_prev), std::abs(slope_curr)});
                            if (std::abs(slope_prev - slope_curr) <= 1e-8 * scale_s) {
                                // Verificar que la fusión preserva exactamente la fuerza y el momento del par
                                const double F_exact = 0.5 * (prev.q0 + prev.q1) * (prev.x1 - prev.x0) +
                                                       0.5 * (seg.q0 + seg.q1) * (seg.x1 - seg.x0);
                                const double F_merg = 0.5 * (prev.q0 + seg.q1) * (seg.x1 - prev.x0);
                                if (std::abs(F_exact - F_merg) <= 1e-10 * scale_q) {
                                    prev.x1 = seg.x1;
                                    prev.q1 = seg.q1;
                                    continue;
                                }
                            }
                        }
                    }
                }
                merged.push_back(seg);
            }

            for (const auto& mseg : merged) {
                if (std::abs(mseg.q0) < 1e-9 && std::abs(mseg.q1) < 1e-9) continue;
                CargaLinealBarra clin{};
                clin.barra_id = bg.barra_id;
                clin.hipotesis_id = csup.hipotesis_id;
                clin.q_ini_kn_m = mseg.q0;
                clin.q_fin_kn_m = mseg.q1;
                clin.x_ini_rel = (mseg.x0 <= 1e-11) ? 0.0 : mseg.x0;
                clin.x_fin_rel = (mseg.x1 >= 1.0 - 1e-11) ? 1.0 : mseg.x1;
                clin.direccion = u_glob;
                clin.en_ejes_locales = false;
                clin.sistema_ejes = SistemaEjesCarga::Generales;
                const bool full_uniform = (clin.x_ini_rel == 0.0 && clin.x_fin_rel == 1.0 &&
                                           std::abs(clin.q_ini_kn_m - clin.q_fin_kn_m) <= 1e-10);
                clin.tipo = full_uniform ? TipoCargaBarra::Uniforme : TipoCargaBarra::Trapezoidal;
                clin.generada_por_panyo = true;
                clin.panyo_origen_id = panyo.id;
                generadas.push_back(clin);
            }
        }
    }

    return generadas;
}

VerificacionEquilibrioRepartoPanyo PanelLoadDistributionEngine::verificar_equilibrio_estatico_reparto(
    const Panyo3d& panyo,
    const std::vector<CargaSuperficialPanyo>& cargas_panyo,
    const std::vector<CargaLinealBarra>& cargas_barras_generadas,
    const std::vector<Barra3d>& barras_obra,
    const std::vector<Nudo3d>& nudos_obra,
    std::uint32_t filtro_hipotesis_id,
    double tolerancia_error
) {
    VerificacionEquilibrioRepartoPanyo res{};

    // 1. Integral superficial exacta sobre cada triángulo recortado (regla de 3 puntos exacta para grado <= 2)
    for (const auto& csup : cargas_panyo) {
        if (csup.panyo_id != panyo.id) continue;
        if (filtro_hipotesis_id != 0 && csup.hipotesis_id != filtro_hipotesis_id) continue;

        const core::Vec3d u_glob = resolver_vector_unitario_global_carga(panyo, csup);
        const auto tris = obtener_triangulos_efectivos_carga_en_panyo(panyo, csup);
        for (const auto& tri : tris) {
            const core::Vec3d& v0 = tri[0];
            const core::Vec3d& v1 = tri[1];
            const core::Vec3d& v2 = tri[2];
            const double area = 0.5 * (v1 - v0).cross(v2 - v0).norm();
            if (area < 1e-14) continue;

            const std::array<core::Vec3d, 3> gps = {
                (v0 * 4.0 + v1 + v2) * (1.0 / 6.0),
                (v0 + v1 * 4.0 + v2) * (1.0 / 6.0),
                (v0 + v1 + v2 * 4.0) * (1.0 / 6.0)
            };
            const double w = area / 3.0;
            for (const auto& gp : gps) {
                const double q = evaluar_intensidad_carga_en_punto(panyo, csup, gp);
                const core::Vec3d df_vec = u_glob * (q * w);
                res.resultante_superficial_kn = res.resultante_superficial_kn + df_vec;
                res.momento_origen_superficial_knm = res.momento_origen_superficial_knm + gp.cross(df_vec);
            }
        }
    }

    // 2. Integral exacta a lo largo de todos los tramos lineales generados en las barras
    auto find_nudo = [&](std::uint32_t nid) -> const Nudo3d* {
        for (const auto& n : nudos_obra) {
            if (n.id == nid) return &n;
        }
        return nullptr;
    };
    auto find_barra = [&](std::uint32_t bid) -> const Barra3d* {
        for (const auto& b : barras_obra) {
            if (b.id == bid) return &b;
        }
        return nullptr;
    };

    bool hay_etiquetadas_por_panyo = false;
    for (const auto& cl : cargas_barras_generadas) {
        if (cl.generada_por_panyo) {
            hay_etiquetadas_por_panyo = true;
            break;
        }
    }

    for (const auto& cl : cargas_barras_generadas) {
        if (hay_etiquetadas_por_panyo) {
            if (!cl.generada_por_panyo || (cl.panyo_origen_id != 0 && cl.panyo_origen_id != panyo.id)) {
                continue;
            }
        }
        if (filtro_hipotesis_id != 0 && cl.hipotesis_id != filtro_hipotesis_id) {
            continue;
        }
        const Barra3d* b = find_barra(cl.barra_id);
        if (!b) continue;
        const Nudo3d* n1 = find_nudo(b->nudo_inicial_id);
        const Nudo3d* n2 = find_nudo(b->nudo_final_id);
        if (!n1 || !n2) continue;

        core::Vec3d u_dir = cl.direccion;
        if (cl.en_ejes_locales || cl.sistema_ejes == SistemaEjesCarga::LocalesElemento) {
            const auto b_axes = core::LocalAxes3d::from_bar_endpoints(n1->pos, n2->pos, b->angulo_giro_rad).value_or(core::LocalAxes3d{});
            u_dir = b_axes.u * cl.direccion.x + b_axes.v * cl.direccion.y + b_axes.w * cl.direccion.z;
        }
        if (u_dir.norm_sq() > 1e-12) {
            u_dir = u_dir.normalized();
        }

        const double x0 = std::clamp(cl.x_ini_rel, 0.0, 1.0);
        const double x1 = std::clamp(cl.x_fin_rel, 0.0, 1.0);
        if (x1 <= x0 + 1e-12) continue;

        const core::Vec3d r_a = n1->pos + (n2->pos - n1->pos) * x0;
        const core::Vec3d r_b = n1->pos + (n2->pos - n1->pos) * x1;
        const double dL = r_a.distance_to(r_b);
        const double q1 = cl.q_ini_kn_m;
        const double q2 = (cl.tipo == TipoCargaBarra::Uniforme) ? cl.q_ini_kn_m : cl.q_fin_kn_m;

        const double f_mag = 0.5 * (q1 + q2) * dL;
        const core::Vec3d f_vec = u_dir * f_mag;
        const core::Vec3d r_weighted = (r_a * (2.0 * q1 + q2) + r_b * (q1 + 2.0 * q2)) * (dL / 6.0);

        res.resultante_barras_kn = res.resultante_barras_kn + f_vec;
        res.momento_origen_barras_knm = res.momento_origen_barras_knm + r_weighted.cross(u_dir);
    }

    res.error_fuerza_kn = (res.resultante_superficial_kn - res.resultante_barras_kn).norm();
    res.error_momento_knm = (res.momento_origen_superficial_knm - res.momento_origen_barras_knm).norm();
    const double tol_f = std::max(tolerancia_error, 1.0e-5 * res.resultante_superficial_kn.norm());
    const double tol_m = std::max(tolerancia_error * 10.0, 1.0e-5 * res.momento_origen_superficial_knm.norm());
    res.en_equilibrio = (res.error_fuerza_kn <= tol_f && res.error_momento_knm <= tol_m);
    return res;
}

// ============================================================================
// P-08.1 & P-24.1: MemberLoadCalculator (`calcesf.dll`)
// ============================================================================

ReaccionesEmpotramientoCargaBarra MemberLoadCalculator::calcular_empotramiento_perfecto(
    const CargaLinealBarra& carga,
    double longitud_barra_m,
    double area_seccion_m2,
    double inercia_m4,
    double canto_h_m,
    double e_mpa,
    double alpha_termico
) noexcept {
    ReaccionesEmpotramientoCargaBarra r{};
    const double L = std::max(0.05, longitud_barra_m);

    auto integrate_hermite_trapezoid = [&](double xi_a, double xi_b, double q_a, double q_b) noexcept {
        const double a = std::clamp(xi_a, 0.0, 1.0);
        const double b = std::clamp(xi_b, 0.0, 1.0);
        if (b <= a + 1e-12) return;
        // Cuadratura de Gauss-Legendre de 3 puntos (exacta para polinomios de grado <= 5; q(xi)*H_i(xi) tiene grado 4)
        constexpr std::array<double, 3> kGp = {-0.77459666924148337704, 0.0, 0.77459666924148337704};
        constexpr std::array<double, 3> kGw = {0.55555555555555555556, 0.88888888888888888889, 0.55555555555555555556};
        const double half_dxi = 0.5 * (b - a);
        const double mid_xi = 0.5 * (a + b);

        for (int g = 0; g < 3; ++g) {
            const double xi = mid_xi + half_dxi * kGp[g];
            const double tau = (xi - a) / (b - a);
            const double q_xi = q_a + (q_b - q_a) * tau;
            const double dx = half_dxi * kGw[g] * L;

            const double h1 = 1.0 - 3.0 * xi * xi + 2.0 * xi * xi * xi;
            const double h2 = L * xi * (1.0 - xi) * (1.0 - xi);
            const double h3 = 3.0 * xi * xi - 2.0 * xi * xi * xi;
            const double h4 = L * xi * xi * (xi - 1.0);

            r.f_local_ini_kn += q_xi * h1 * dx;
            r.m_empotramiento_ini_knm += q_xi * h2 * dx;
            r.f_local_fin_kn += q_xi * h3 * dx;
            r.m_empotramiento_fin_knm += q_xi * h4 * dx;
        }
    };

    switch (carga.tipo) {
        case TipoCargaBarra::Uniforme: {
            const double q = carga.q_ini_kn_m;
            if (carga.x_ini_rel <= 1e-9 && carga.x_fin_rel >= 1.0 - 1e-9) {
                r.f_local_ini_kn = 0.5 * q * L;
                r.f_local_fin_kn = 0.5 * q * L;
                r.m_empotramiento_ini_knm = (q * L * L) / 12.0;
                r.m_empotramiento_fin_knm = -(q * L * L) / 12.0;
            } else {
                integrate_hermite_trapezoid(carga.x_ini_rel, carga.x_fin_rel, q, q);
            }
            break;
        }
        case TipoCargaBarra::Puntual: {
            const double P = carga.q_ini_kn_m;
            const double a = std::clamp(carga.x_ini_rel, 0.0, 1.0) * L;
            const double b = L - a;
            r.f_local_ini_kn = P * (b * b * (3.0 * a + b)) / (L * L * L);
            r.f_local_fin_kn = P * (a * a * (a + 3.0 * b)) / (L * L * L);
            r.m_empotramiento_ini_knm = (P * a * b * b) / (L * L);
            r.m_empotramiento_fin_knm = -(P * a * a * b) / (L * L);
            break;
        }
        case TipoCargaBarra::Trapezoidal:
        case TipoCargaBarra::Triangular: {
            const double q1 = carga.q_ini_kn_m;
            const double q2 = (carga.tipo == TipoCargaBarra::Triangular && std::abs(carga.q_fin_kn_m) < 1e-9)
                ? 0.0
                : carga.q_fin_kn_m;
            integrate_hermite_trapezoid(carga.x_ini_rel, carga.x_fin_rel, q1, q2);
            break;
        }
        case TipoCargaBarra::MomentoPuntual: {
            const double M = carga.q_ini_kn_m;
            const double a = std::clamp(carga.x_ini_rel, 0.0, 1.0) * L;
            const double b = L - a;
            r.f_local_ini_kn = -(6.0 * M * a * b) / (L * L * L);
            r.f_local_fin_kn = +(6.0 * M * a * b) / (L * L * L);
            r.m_empotramiento_ini_knm = M * b * (2.0 * a - b) / (L * L);
            r.m_empotramiento_fin_knm = M * a * (2.0 * b - a) / (L * L);
            break;
        }
        case TipoCargaBarra::IncrementoTemperatura: {
            const double e_kn_m2 = e_mpa * 1000.0;
            r.axil_termico_o_pretensado_kn = e_kn_m2 * area_seccion_m2 * alpha_termico * carga.delta_temp_uniforme_c;
            const double m_grad = e_kn_m2 * inercia_m4 * alpha_termico * (carga.delta_temp_gradiente_c / std::max(0.02, canto_h_m));
            r.m_empotramiento_ini_knm = m_grad;
            r.m_empotramiento_fin_knm = -m_grad;
            break;
        }
        case TipoCargaBarra::Pretensado: {
            r.axil_termico_o_pretensado_kn = -carga.axil_pretensado_kn;
            const double m_pret = carga.axil_pretensado_kn * carga.excentricidad_pretensado_m;
            r.m_empotramiento_ini_knm = -m_pret;
            r.m_empotramiento_fin_knm = +m_pret;
            break;
        }
    }
    return r;
}

} // namespace cypeclon::model
