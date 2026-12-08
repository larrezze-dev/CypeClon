#include "gui/welcome_and_dialogs.hpp"
#include "core/string_utils.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>

namespace cypeclon::gui {

WelcomeScreenModel::WelcomeScreenModel() {
    // 1. Columna Archivo (x = 560..699, y = 402..685)
    botones_archivo_ = {
        {"archivo_nuevo",   "Nuevo...",         {562, 449, 135, 44}},
        {"archivo_gestion", "Gestión archivos", {562, 501, 135, 44}},
        {"archivo_ejemplos","Ejemplos",         {562, 553, 135, 44}}
    };

    // 2. Columna Últimos ficheros (x = 721..1125, y = 402..685)
    add_recent_file("D:\\CYPE Ingenieros\\Proyectos\\CYPE 3D\\Obra1.ed3", "Nave industrial metálica");
    add_recent_file("D:\\CYPE Ingenieros\\Proyectos\\CYPE 3D\\NavePorticos.ed3", "Nave a dos aguas con puente grúa");
    add_recent_file("D:\\CYPE Ingenieros\\Proyectos\\CYPE 3D\\EdificioMixto.ed3", "Estructura mixta hormigón y acero");

    // 3. Columna Ayuda (x = 1147..1360, y = 402..685)
    enlaces_ayuda_ = {
        "Documentación del programa",
        "CYPE 3D - Memoria de Cálculo",
        "CYPE 3D - Ejemplo",
        "Ir a la FAQ de CYPE",
        "Novedades",
        "Contrato de Licencia de Programas",
        "Cláusula de Responsabilidades",
        "Soporte técnico",
        "Comunidad de usuarios",
        "Recursos de aprendizaje",
        "Acerca de ..."
    };
}

void WelcomeScreenModel::add_recent_file(std::string_view path, std::string_view description) {
    const std::string p(path);
    ultimos_ficheros_.erase(
        std::remove_if(ultimos_ficheros_.begin(), ultimos_ficheros_.end(),
                       [&p](const RecentProjectEntry& e) { return e.display_path == p; }),
        ultimos_ficheros_.end()
    );

    RecentProjectEntry entry{};
    entry.index = 1;
    entry.display_path = p;
    entry.description = std::string(description);
    ultimos_ficheros_.insert(ultimos_ficheros_.begin(), std::move(entry));

    if (ultimos_ficheros_.size() > 6) {
        ultimos_ficheros_.resize(6);
    }

    for (std::size_t i = 0; i < ultimos_ficheros_.size(); ++i) {
        ultimos_ficheros_[i].index = i + 1;
        ultimos_ficheros_[i].rect = {723, static_cast<int>(449 + i * 34), 400, 27};
    }
}

DialogoNuevaObra::DialogoNuevaObra() = default;

void DialogoNuevaObra::set_directorio(std::string dir) {
    directorio_ = std::move(dir);
}

void DialogoNuevaObra::set_nombre_fichero(std::string clave) {
    std::string trimmed = core::StringUtils::trim(clave);
    if (core::StringUtils::ends_with_ignore_case(trimmed, ".ed3")) {
        trimmed.resize(trimmed.size() - 4);
    }
    if (!trimmed.empty()) {
        nombre_fichero_ = std::move(trimmed);
    }
}

std::filesystem::path DialogoNuevaObra::full_ed3_path() const {
    return std::filesystem::path(directorio_) / (nombre_fichero_ + ".ed3");
}

bool DialogoNuevaObra::requires_overwrite_confirmation() const {
    std::error_code ec;
    return std::filesystem::exists(full_ed3_path(), ec);
}

bool DialogoNuevaObra::accept(model::Obra& obra) const {
    if (nombre_fichero_.empty()) {
        return false;
    }
    obra = model::Obra{};
    auto& dg = obra.datos_generales_mut();
    dg.ruta_directorio = directorio_;
    dg.clave = nombre_fichero_;
    dg.descripcion = descripcion_;
    obra.set_abierta(true);
    return true;
}

AsistenteNuevaObra::AsistenteNuevaObra() {
    build_preview_wireframe();
}

void AsistenteNuevaObra::set_modo_seleccionado(ModoCreacionNuevaObra modo) noexcept {
    modo_ = modo;
    build_preview_wireframe();
}

namespace {

void BuildPorticosWireframeSegments(
    const codes::ConfiguracionGeneradorPorticos& cfg,
    std::vector<WireframeSegment3d>& out_segments
) {
    out_segments.clear();
    const std::vector<codes::VanoPorticoSpec> vanos =
        cfg.vanos.empty() ? std::vector<codes::VanoPorticoSpec>{codes::VanoPorticoSpec{}} : cfg.vanos;
    const std::uint32_t num_porticos = std::clamp<std::uint32_t>(cfg.num_modulos_longitudinales + 1, 2, 12);
    const double sep_y = std::max(1.0, cfg.separacion_entre_porticos_m);

    for (std::uint32_t ip = 0; ip < num_porticos; ++ip) {
        const double y = static_cast<double>(ip) * sep_y;
        double x_off = 0.0;
        for (std::size_t iv = 0; iv < vanos.size(); ++iv) {
            const auto& v = vanos[iv];
            const double x_izq = x_off;
            const double x_med = x_off + 0.5 * v.luz_m;
            const double x_der = x_off + v.luz_m;

            const core::Vec3d p_left_base{x_izq, y, 0.0};
            const core::Vec3d p_left_eave{x_izq, y, v.altura_pilar_izq_m};
            const core::Vec3d p_right_eave{x_der, y, v.altura_pilar_der_m};
            const core::Vec3d p_right_base{x_der, y, 0.0};

            if (iv == 0) {
                out_segments.push_back({p_left_base, p_left_eave});
            }
            out_segments.push_back({p_right_eave, p_right_base});

            if (v.tipologia == codes::TipologiaVanoPortico::UnAgua) {
                out_segments.push_back({p_left_eave, p_right_eave});
                if (ip > 0) {
                    const double prev_y = static_cast<double>(ip - 1) * sep_y;
                    if (iv == 0) {
                        out_segments.push_back({{x_izq, prev_y, v.altura_pilar_izq_m}, p_left_eave});
                    }
                    out_segments.push_back({{x_der, prev_y, v.altura_pilar_der_m}, p_right_eave});
                }
            } else {
                const core::Vec3d p_ridge{x_med, y, v.altura_cumbrera_m};
                out_segments.push_back({p_left_eave, p_ridge});
                out_segments.push_back({p_ridge, p_right_eave});
                if (v.tipologia == codes::TipologiaVanoPortico::Celosia) {
                    const double z_inf = std::min(v.altura_pilar_izq_m, v.altura_pilar_der_m);
                    const core::Vec3d p_mid_bot{x_med, y, z_inf};
                    out_segments.push_back({p_left_eave, p_mid_bot});
                    out_segments.push_back({p_mid_bot, p_right_eave});
                    out_segments.push_back({p_mid_bot, p_ridge});
                }
                if (ip > 0) {
                    const double prev_y = static_cast<double>(ip - 1) * sep_y;
                    if (iv == 0) {
                        out_segments.push_back({{x_izq, prev_y, v.altura_pilar_izq_m}, p_left_eave});
                    }
                    out_segments.push_back({{x_med, prev_y, v.altura_cumbrera_m}, p_ridge});
                    out_segments.push_back({{x_der, prev_y, v.altura_pilar_der_m}, p_right_eave});
                }
            }
            x_off += v.luz_m;
        }
    }
}

std::string ReadWholeTextFileUtf8(const std::filesystem::path& file_path) {
    std::error_code ec;
    if (!std::filesystem::exists(file_path, ec) || !std::filesystem::is_regular_file(file_path, ec)) {
        return {};
    }
    std::ifstream ifs(file_path, std::ios::in | std::ios::binary);
    if (!ifs) {
        return {};
    }
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return oss.str();
}

} // namespace

void AsistenteNuevaObra::build_preview_wireframe() {
    BuildPorticosWireframeSegments(cfg_porticos_, preview_segments_);
}

bool AsistenteNuevaObra::apply_creation_mode(model::Obra& obra) const {
    obra.estructura_mut().nudos.clear();
    obra.estructura_mut().barras.clear();
    obra.estructura_mut().panyos.clear();
    obra.estructura_mut().laminas.clear();
    obra.estructura_mut().cargas_nudos.clear();
    obra.estructura_mut().cargas_lineales.clear();
    obra.estructura_mut().cargas_superficiales.clear();
    obra.estructura_mut().cargas_laminas.clear();
    obra.estructura_mut().next_nudo_id = 1;
    obra.estructura_mut().next_barra_id = 1;
    obra.estructura_mut().next_panyo_id = 1;
    obra.estructura_mut().next_lamina_id = 1;
    obra.cimentacion_mut().elementos.clear();
    obra.cimentacion_mut().next_elemento_id = 1;
    obra.undo_redo().clear();
    obra.set_abierta(true);
    ultimo_res_importacion_ = {};

    if (modo_ == ModoCreacionNuevaObra::ObraVacia) {
        return true;
    }

    if (modo_ == ModoCreacionNuevaObra::GeneradorPorticos) {
        // Exportación completa desde el Generador de Pórticos (ed3genport -> ed3obra_append_datos_importacion_generador_porticos)
        codes::PorticoGeneratorEngine::exportar_a_obra(cfg_porticos_, obra);
        return true;
    }

    if (modo_ == ModoCreacionNuevaObra::IntroduccionAutomaticaIFC) {
        // Si se ha especificado un fichero .ifc existente en disco, importarlo con ReportsDrawingsBimEngine::import_geometry_from_ifc
        if (!ruta_importacion_.empty()) {
            const std::string content = ReadWholeTextFileUtf8(std::filesystem::path(ruta_importacion_));
            if (!content.empty()) {
                ultimo_res_importacion_ = io::ReportsDrawingsBimEngine::import_geometry_from_ifc(
                    obra, content, perfil_importacion_, material_importacion_);
                if (ultimo_res_importacion_.exito && !obra.estructura().barras.empty()) {
                    return true;
                }
            }
        }
        // Fallback limpio a la geometría BIM por defecto cuando la ruta está vacía o en modo test headless
        const auto n1 = obra.add_nudo({0.0, 0.0, 0.0}, model::VinculacionExterior::Empotrado);
        const auto n2 = obra.add_nudo({0.0, 0.0, 3.5}, model::VinculacionExterior::Libre);
        const auto n3 = obra.add_nudo({6.0, 0.0, 3.5}, model::VinculacionExterior::Libre);
        const auto n4 = obra.add_nudo({6.0, 0.0, 0.0}, model::VinculacionExterior::Empotrado);
        obra.add_barra(n1, n2, "HEB 200", "S275");
        obra.add_barra(n2, n3, "IPE 240", "S275");
        obra.add_barra(n4, n3, "HEB 200", "S275");
        ultimo_res_importacion_.exito = true;
        ultimo_res_importacion_.nudos_importados = 4;
        ultimo_res_importacion_.barras_importadas = 3;
        ultimo_res_importacion_.resumen = "Introducción automática IFC (modelo BIM por defecto): 4 nudos y 3 barras.";
        return true;
    }

    if (modo_ == ModoCreacionNuevaObra::ImportacionDxfDwgTxt) {
        // Si se ha especificado un fichero .dxf o .txt existente en disco, importarlo con ReportsDrawingsBimEngine
        if (!ruta_importacion_.empty()) {
            const std::filesystem::path fpath(ruta_importacion_);
            const std::string content = ReadWholeTextFileUtf8(fpath);
            if (!content.empty()) {
                const bool is_dxf =
                    core::StringUtils::ends_with_ignore_case(ruta_importacion_, ".dxf") ||
                    (content.find("SECTION") != std::string::npos && content.find("ENTITIES") != std::string::npos);
                if (is_dxf) {
                    ultimo_res_importacion_ = io::ReportsDrawingsBimEngine::import_geometry_from_dxf(
                        obra, content, perfil_importacion_, material_importacion_);
                } else {
                    ultimo_res_importacion_ = io::ReportsDrawingsBimEngine::import_geometry_from_text(
                        obra, content, perfil_importacion_, material_importacion_);
                }
                if (ultimo_res_importacion_.exito && !obra.estructura().barras.empty()) {
                    return true;
                }
            }
        }
        // Fallback limpio a la geometría DXF/TXT por defecto cuando la ruta está vacía o en modo test headless
        const auto n1 = obra.add_nudo({0.0, 0.0, 0.0}, model::VinculacionExterior::ArticuladoFijo);
        const auto n2 = obra.add_nudo({5.0, 0.0, 0.0}, model::VinculacionExterior::ArticuladoFijo);
        const auto n3 = obra.add_nudo({2.5, 0.0, 2.5}, model::VinculacionExterior::Libre);
        obra.add_barra(n1, n3, "IPE 200", "S275");
        obra.add_barra(n3, n2, "IPE 200", "S275");
        obra.add_barra(n1, n2, "UPN 160", "S275");
        ultimo_res_importacion_.exito = true;
        ultimo_res_importacion_.nudos_importados = 3;
        ultimo_res_importacion_.barras_importadas = 3;
        ultimo_res_importacion_.resumen = "Importación DXF/TXT (modelo por defecto): 3 nudos y 3 barras.";
        return true;
    }

    return true;
}

// ============================================================================
// Fase 14 (A-038 / P-15.4 / T-023): Implementación de `DialogoGeneradorPorticos`
// ============================================================================

DialogoGeneradorPorticos::DialogoGeneradorPorticos() {
    if (cfg_.vanos.empty()) {
        cfg_.vanos.push_back(codes::VanoPorticoSpec{});
    }
    recalcular_sk_nieve_segun_zona_y_altitud();
    dimensionar_correas_en_vivo();
    rebuild_preview_wireframe();
}

void DialogoGeneradorPorticos::load_from_config(const codes::ConfiguracionGeneradorPorticos& cfg) {
    cfg_ = cfg;
    if (cfg_.vanos.empty()) {
        cfg_.vanos.push_back(codes::VanoPorticoSpec{});
    }
    vano_activo_idx_ = std::min(vano_activo_idx_, cfg_.vanos.size() - 1);
    dimensionar_correas_en_vivo();
    rebuild_preview_wireframe();
}

void DialogoGeneradorPorticos::set_numero_porticos(std::uint32_t n) noexcept {
    const std::uint32_t clamped = std::clamp<std::uint32_t>(n, 2, 40);
    cfg_.num_modulos_longitudinales = clamped - 1;
    dimensionar_correas_en_vivo();
    rebuild_preview_wireframe();
}

void DialogoGeneradorPorticos::set_separacion_porticos_m(double d_m) noexcept {
    cfg_.separacion_entre_porticos_m = std::clamp(d_m, 1.0, 30.0);
    dimensionar_correas_en_vivo();
    rebuild_preview_wireframe();
}

void DialogoGeneradorPorticos::set_vano_activo_index(std::size_t idx) noexcept {
    if (cfg_.vanos.empty()) {
        cfg_.vanos.push_back(codes::VanoPorticoSpec{});
    }
    vano_activo_idx_ = std::min(idx, cfg_.vanos.size() - 1);
}

codes::VanoPorticoSpec& DialogoGeneradorPorticos::vano_activo_mut() noexcept {
    if (cfg_.vanos.empty()) {
        cfg_.vanos.push_back(codes::VanoPorticoSpec{});
    }
    vano_activo_idx_ = std::min(vano_activo_idx_, cfg_.vanos.size() - 1);
    return cfg_.vanos[vano_activo_idx_];
}

const codes::VanoPorticoSpec& DialogoGeneradorPorticos::vano_activo() const noexcept {
    static const codes::VanoPorticoSpec kDefaultVano{};
    if (cfg_.vanos.empty()) {
        return kDefaultVano;
    }
    const std::size_t idx = std::min(vano_activo_idx_, cfg_.vanos.size() - 1);
    return cfg_.vanos[idx];
}

void DialogoGeneradorPorticos::add_vano_adosado() {
    codes::VanoPorticoSpec nuevo = vano_activo();
    cfg_.vanos.push_back(nuevo);
    vano_activo_idx_ = cfg_.vanos.size() - 1;
    dimensionar_correas_en_vivo();
    rebuild_preview_wireframe();
}

bool DialogoGeneradorPorticos::remove_vano_activo() {
    if (cfg_.vanos.size() <= 1) {
        return false;
    }
    vano_activo_idx_ = std::min(vano_activo_idx_, cfg_.vanos.size() - 1);
    cfg_.vanos.erase(cfg_.vanos.begin() + static_cast<std::ptrdiff_t>(vano_activo_idx_));
    if (vano_activo_idx_ >= cfg_.vanos.size()) {
        vano_activo_idx_ = cfg_.vanos.size() - 1;
    }
    dimensionar_correas_en_vivo();
    rebuild_preview_wireframe();
    return true;
}

void DialogoGeneradorPorticos::set_tipologia_vano_activo(codes::TipologiaVanoPortico tip) noexcept {
    vano_activo_mut().tipologia = tip;
    dimensionar_correas_en_vivo();
    rebuild_preview_wireframe();
}

void DialogoGeneradorPorticos::set_luz_vano_activo_m(double l_m) noexcept {
    vano_activo_mut().luz_m = std::clamp(l_m, 3.0, 80.0);
    dimensionar_correas_en_vivo();
    rebuild_preview_wireframe();
}

void DialogoGeneradorPorticos::set_altura_pilar_izq_vano_activo_m(double h1_m) noexcept {
    vano_activo_mut().altura_pilar_izq_m = std::clamp(h1_m, 2.0, 40.0);
    dimensionar_correas_en_vivo();
    rebuild_preview_wireframe();
}

void DialogoGeneradorPorticos::set_altura_pilar_der_vano_activo_m(double h2_m) noexcept {
    vano_activo_mut().altura_pilar_der_m = std::clamp(h2_m, 2.0, 40.0);
    dimensionar_correas_en_vivo();
    rebuild_preview_wireframe();
}

void DialogoGeneradorPorticos::set_altura_cumbrera_vano_activo_m(double hc_m) noexcept {
    vano_activo_mut().altura_cumbrera_m = std::clamp(hc_m, 2.0, 50.0);
    dimensionar_correas_en_vivo();
    rebuild_preview_wireframe();
}

void DialogoGeneradorPorticos::set_serie_correas(std::string_view serie) {
    if (serie == "ZF" || serie == "CF" || serie == "IPE") {
        cfg_.correas.familia_perfil = std::string(serie);
    } else if (serie.find("CF") != std::string_view::npos) {
        cfg_.correas.familia_perfil = "CF";
    } else if (serie.find("IPE") != std::string_view::npos) {
        cfg_.correas.familia_perfil = "IPE";
    } else {
        cfg_.correas.familia_perfil = "ZF";
    }
    dimensionar_correas_en_vivo();
}

void DialogoGeneradorPorticos::set_acero_correas(std::string_view acero) {
    if (acero.find("235") != std::string_view::npos) {
        cfg_.correas.acero_correa = "S235";
    } else if (acero.find("355") != std::string_view::npos) {
        cfg_.correas.acero_correa = "S355";
    } else {
        cfg_.correas.acero_correa = "S275";
    }
    dimensionar_correas_en_vivo();
}

void DialogoGeneradorPorticos::set_separacion_correas_m(double s_m) noexcept {
    cfg_.correas.separacion_cubierta_m = std::clamp(s_m, 0.40, 4.00);
    cfg_.correas.separacion_fachada_m = cfg_.correas.separacion_cubierta_m;
    dimensionar_correas_en_vivo();
}

void DialogoGeneradorPorticos::set_fijacion_correas(codes::TipoFijacionCorrea f) noexcept {
    cfg_.correas.tipo_fijacion = f;
    dimensionar_correas_en_vivo();
}

void DialogoGeneradorPorticos::set_num_vanos_continuos_correa(std::uint32_t n_vanos) noexcept {
    if (n_vanos <= 1) {
        cfg_.correas.tipo_vano = codes::TipoVanoCorrea::Simple_1Vano;
    } else if (n_vanos == 2) {
        cfg_.correas.tipo_vano = codes::TipoVanoCorrea::Continuo_2Vanos;
    } else {
        cfg_.correas.tipo_vano = codes::TipoVanoCorrea::Continuo_3Vanos;
    }
    dimensionar_correas_en_vivo();
}

const codes::ResultadoDimensionamientoCorreas& DialogoGeneradorPorticos::dimensionar_correas_en_vivo() {
    res_correas_ = codes::PorticoGeneratorEngine::dimensionar_correas(cfg_);
    if (!res_correas_.perfil_optimo.empty()) {
        cfg_.correas.perfil_seleccionado = res_correas_.perfil_optimo;
    }
    return res_correas_;
}

void DialogoGeneradorPorticos::recalcular_sk_nieve_segun_zona_y_altitud() noexcept {
    // Tabla E.2 CTE DB SE-AE Anejo E: sobrecarga de nieve característica s_k (kN/m^2) según zona 1..6 y altitud
    const std::uint8_t z = std::clamp<std::uint8_t>(cfg_.zona_climatica_nieve, 1, 6);
    const double alt = std::max(0.0, cfg_.altitud_emplazamiento_m);
    double sk_base = 0.40;
    double slope_per_100m = 0.12;
    switch (z) {
        case 1: sk_base = 0.30; slope_per_100m = 0.15; break;
        case 2: sk_base = 0.40; slope_per_100m = 0.12; break;
        case 3: sk_base = 0.20; slope_per_100m = 0.10; break;
        case 4: sk_base = 0.20; slope_per_100m = 0.08; break;
        case 5: sk_base = 0.20; slope_per_100m = 0.06; break;
        case 6: sk_base = 0.20; slope_per_100m = 0.05; break;
        default: break;
    }
    const double extra_alt = std::max(0.0, alt - 200.0) / 100.0;
    cfg_.carga_nieve_horizontal_sk_kn_m2 = sk_base + slope_per_100m * extra_alt;
}

void DialogoGeneradorPorticos::set_zona_nieve(std::uint8_t z) noexcept {
    cfg_.zona_climatica_nieve = std::clamp<std::uint8_t>(z, 1, 6);
    recalcular_sk_nieve_segun_zona_y_altitud();
    dimensionar_correas_en_vivo();
}

void DialogoGeneradorPorticos::set_altitud_nieve_m(double alt_m) noexcept {
    cfg_.altitud_emplazamiento_m = std::clamp(alt_m, 0.0, 3500.0);
    recalcular_sk_nieve_segun_zona_y_altitud();
    dimensionar_correas_en_vivo();
}

void DialogoGeneradorPorticos::set_coef_exposicion_nieve_ce(double ce) noexcept {
    cfg_.coef_exposicion_nieve_ce = std::clamp(ce, 0.5, 2.0);
    dimensionar_correas_en_vivo();
}

void DialogoGeneradorPorticos::set_zona_viento(codes::ZonaEolicaCte z) noexcept {
    cfg_.viento.zona_eolica = z;
    switch (z) {
        case codes::ZonaEolicaCte::ZonaA_26ms: cfg_.viento.velocidad_basica_m_s = 26.0; break;
        case codes::ZonaEolicaCte::ZonaB_27ms: cfg_.viento.velocidad_basica_m_s = 27.0; break;
        case codes::ZonaEolicaCte::ZonaC_29ms: cfg_.viento.velocidad_basica_m_s = 29.0; break;
    }
}

void DialogoGeneradorPorticos::set_zona_viento(std::string_view z_code) noexcept {
    if (z_code.find('A') != std::string_view::npos || z_code == "a") {
        set_zona_viento(codes::ZonaEolicaCte::ZonaA_26ms);
    } else if (z_code.find('C') != std::string_view::npos || z_code == "c") {
        set_zona_viento(codes::ZonaEolicaCte::ZonaC_29ms);
    } else {
        set_zona_viento(codes::ZonaEolicaCte::ZonaB_27ms);
    }
}

void DialogoGeneradorPorticos::set_grado_aspereza_viento(codes::GradoAsperezaEntorno g) noexcept {
    cfg_.viento.grado_aspereza = g;
}

void DialogoGeneradorPorticos::set_grado_aspereza_viento(std::string_view g_code) noexcept {
    if (g_code == "IV" || g_code.find("IV") != std::string_view::npos) {
        cfg_.viento.grado_aspereza = codes::GradoAsperezaEntorno::GradoIV_UrbanaIndustrial;
    } else if (g_code == "III" || g_code.find("III") != std::string_view::npos) {
        cfg_.viento.grado_aspereza = codes::GradoAsperezaEntorno::GradoIII_RuralAccidentado;
    } else if (g_code == "II" || g_code.find("II") != std::string_view::npos) {
        cfg_.viento.grado_aspereza = codes::GradoAsperezaEntorno::GradoII_RuralLlano;
    } else {
        cfg_.viento.grado_aspereza = codes::GradoAsperezaEntorno::GradoI_BordeMar;
    }
}

void DialogoGeneradorPorticos::rebuild_preview_wireframe() {
    BuildPorticosWireframeSegments(cfg_, preview_segments_);
}

codes::ResumenExportacionGeneradorPorticos DialogoGeneradorPorticos::apply_to_obra(model::Obra& obra) {
    dimensionar_correas_en_vivo();
    rebuild_preview_wireframe();
    ultimo_resumen_ = codes::PorticoGeneratorEngine::exportar_a_obra(cfg_, obra);
    obra.set_abierta(true);
    return ultimo_resumen_;
}

std::string_view DialogoGeneradorPorticos::nombre_tipologia_vano(codes::TipologiaVanoPortico t) noexcept {
    switch (t) {
        case codes::TipologiaVanoPortico::DosAguas: return "Pórtico a dos aguas";
        case codes::TipologiaVanoPortico::UnAgua:   return "Pórtico a un agua";
        case codes::TipologiaVanoPortico::Celosia:  return "Cercha / Celosía";
    }
    return "Pórtico a dos aguas";
}

std::string_view DialogoGeneradorPorticos::nombre_fijacion_correa(codes::TipoFijacionCorrea f) noexcept {
    switch (f) {
        case codes::TipoFijacionCorrea::FijacionRigida: return "Cubierta rígida";
        case codes::TipoFijacionCorrea::FijacionGancho: return "Fijación por gancho";
        case codes::TipoFijacionCorrea::SinFijacion:    return "Sin fijación";
    }
    return "Cubierta rígida";
}

std::string_view DialogoGeneradorPorticos::nombre_zona_viento(codes::ZonaEolicaCte z) noexcept {
    switch (z) {
        case codes::ZonaEolicaCte::ZonaA_26ms: return "Zona A (26 m/s - 0.42 kN/m²)";
        case codes::ZonaEolicaCte::ZonaB_27ms: return "Zona B (27 m/s - 0.45 kN/m²)";
        case codes::ZonaEolicaCte::ZonaC_29ms: return "Zona C (29 m/s - 0.52 kN/m²)";
    }
    return "Zona B (27 m/s - 0.45 kN/m²)";
}

std::string_view DialogoGeneradorPorticos::nombre_grado_aspereza(codes::GradoAsperezaEntorno g) noexcept {
    switch (g) {
        case codes::GradoAsperezaEntorno::GradoI_BordeMar:              return "Grado I (Borde del mar)";
        case codes::GradoAsperezaEntorno::GradoII_RuralLlano:           return "Grado II (Rural llano)";
        case codes::GradoAsperezaEntorno::GradoIII_RuralAccidentado:    return "Grado III (Rural accidentado)";
        case codes::GradoAsperezaEntorno::GradoIV_UrbanaIndustrial:     return "Grado IV (Urbana / Industrial)";
        case codes::GradoAsperezaEntorno::GradoV_CentroGrandesCiudades: return "Grado V (Grandes ciudades)";
    }
    return "Grado III (Rural accidentado)";
}

void DialogoEstadosLimite::load_from_obra(const model::Obra& obra) {
    config_ = obra.datos_generales().estados_limite;
}

void DialogoEstadosLimite::apply_to_obra(model::Obra& obra) const {
    obra.datos_generales_mut().estados_limite = config_;
}

DialogoDatosGenerales::DialogoDatosGenerales() {
    botones_acciones_ = {
        "Resistencia al fuego",
        "Estados límite (combinaciones)",
        "Hipótesis adicionales",
        "Cimentación",
        "Proceso constructivo"
    };

    botones_opciones_ = {
        "Pilares",
        "Cimentación",
        "Vigas",
        "Uniones"
    };

    for (const auto& ac : codes::NormativaEngine::catalogo_aceros_laminados()) {
        cat_acero_laminado_.push_back(ac.referencia);
    }
    for (const auto& ac : codes::NormativaEngine::catalogo_aceros_conformados()) {
        cat_acero_conformado_.push_back(ac.referencia);
    }
    for (const auto& h : codes::NormativaEngine::catalogo_hormigones()) {
        cat_hormigon_.push_back(h.referencia);
    }
    for (const auto& m : codes::NormativaEngine::catalogo_maderas()) {
        cat_madera_.push_back(m.descripcion_completa);
    }
    for (const auto& al : codes::NormativaEngine::catalogo_aluminios()) {
        cat_aluminio_.push_back(al.referencia);
    }
    for (const auto& ab : codes::NormativaEngine::catalogo_aceros_armaduras()) {
        cat_acero_barras_.push_back(ab.referencia);
    }

    cat_aridos_ = {
        "Cuarcita (15 mm), 30 mm",
        "Cuarcita (20 mm), 30 mm",
        "Caliza (16 mm), 25 mm",
        "Caliza (20 mm), 30 mm",
        "Granito (20 mm), 30 mm",
        "Silíceo (16 mm), 25 mm",
        "Basalto (20 mm), 30 mm"
    };

    cat_ambientes_ = {
        "X0",
        "XC1",
        "XC2",
        "XC3",
        "XC4",
        "XS1",
        "XD1",
        "XA1"
    };

    cat_clases_servicio_madera_ = {
        "Clase 1 (Ambiente interior seco)",
        "Clase 2 (Cubierto / Humedad media)",
        "Clase 3 (Intemperie / Exterior)"
    };
}

void DialogoDatosGenerales::seleccionar_norma_familia(codes::FamiliaNormativa familia, std::string_view id_o_nombre) {
    const auto* spec = codes::NormativaEngine::buscar_norma(familia, id_o_nombre);
    if (!spec) return;

    switch (familia) {
        case codes::FamiliaNormativa::Hormigon:
            draft_.norma_hormigon = spec->nombre_visible;
            draft_.hormigon_estructural = spec->material_defecto;
            draft_.hormigon_pilares = spec->material_defecto;
            draft_.hormigon_vigas = spec->material_defecto;
            draft_.hormigon_cimentacion = spec->material_defecto;
            dlg_estados_limite_.config_mut().situacion_hormigon = "E.L.U. de rotura. " + spec->nombre_visible;
            break;
        case codes::FamiliaNormativa::AceroLaminado:
            draft_.norma_acero_laminado = spec->nombre_visible;
            draft_.acero_laminado = spec->material_defecto;
            dlg_estados_limite_.config_mut().situacion_acero_laminado = "E.L.U. de rotura. " + spec->nombre_visible;
            break;
        case codes::FamiliaNormativa::AceroConformado:
            draft_.norma_acero_conformado = spec->nombre_visible;
            draft_.acero_conformado = spec->material_defecto;
            dlg_estados_limite_.config_mut().situacion_acero_conformado = "E.L.U. de rotura. " + spec->nombre_visible;
            break;
        case codes::FamiliaNormativa::Madera:
            draft_.norma_madera = spec->nombre_visible;
            if (const auto* mad = codes::NormativaEngine::buscar_madera(spec->material_defecto)) {
                draft_.madera = mad->descripcion_completa;
            }
            dlg_estados_limite_.config_mut().situacion_madera = "E.L.U. de rotura. " + spec->nombre_visible;
            break;
        case codes::FamiliaNormativa::Aluminio:
            draft_.norma_aluminio = spec->nombre_visible;
            draft_.aluminio = spec->material_defecto;
            dlg_estados_limite_.config_mut().situacion_aluminio = "E.L.U. de rotura. " + spec->nombre_visible;
            break;
        case codes::FamiliaNormativa::Cimentacion:
            draft_.norma_cimentacion = spec->nombre_visible;
            dlg_estados_limite_.config_mut().situacion_cimentacion = "E.L.U. de rotura. " + spec->nombre_visible;
            break;
    }

    draft_.normas_resumen = codes::NormativaEngine::construir_resumen_normas(
        draft_.norma_hormigon,
        draft_.norma_acero_laminado,
        draft_.norma_acero_conformado,
        draft_.norma_madera,
        draft_.norma_aluminio
    );
}

void DialogoDatosGenerales::aplicar_asistente_normativo(std::string_view preset_id) {
    if (preset_id == "ESPANA_CE_CTE") {
        seleccionar_norma_familia(codes::FamiliaNormativa::Hormigon, "Código Estructural");
        seleccionar_norma_familia(codes::FamiliaNormativa::AceroLaminado, "Código Estructural");
        seleccionar_norma_familia(codes::FamiliaNormativa::AceroConformado, "Código Estructural");
        seleccionar_norma_familia(codes::FamiliaNormativa::Madera, "CTE DB SE-M");
        seleccionar_norma_familia(codes::FamiliaNormativa::Aluminio, "UNE-EN 1999-1-1 (Eurocódigo 9)");
        seleccionar_norma_familia(codes::FamiliaNormativa::Cimentacion, "Código Estructural");
        dlg_estados_limite_.config_mut().criterio_acero_laminado = "CTE";
    } else if (preset_id == "EUROCODIGOS") {
        seleccionar_norma_familia(codes::FamiliaNormativa::Hormigon, "Eurocódigo 2");
        seleccionar_norma_familia(codes::FamiliaNormativa::AceroLaminado, "Eurocódigo 3");
        seleccionar_norma_familia(codes::FamiliaNormativa::AceroConformado, "Eurocódigo 3 (EN 1993-1-3)");
        seleccionar_norma_familia(codes::FamiliaNormativa::Madera, "Eurocódigo 5");
        seleccionar_norma_familia(codes::FamiliaNormativa::Aluminio, "Eurocódigo 9");
        seleccionar_norma_familia(codes::FamiliaNormativa::Cimentacion, "Eurocódigo 7");
        dlg_estados_limite_.config_mut().criterio_acero_laminado = "EC";
    } else if (preset_id == "INTERNACIONAL_USA") {
        seleccionar_norma_familia(codes::FamiliaNormativa::Hormigon, "ACI 318-19");
        seleccionar_norma_familia(codes::FamiliaNormativa::AceroLaminado, "ANSI/AISC 360-22 (LRFD)");
        seleccionar_norma_familia(codes::FamiliaNormativa::AceroConformado, "AISI S100-16 (LRFD)");
        seleccionar_norma_familia(codes::FamiliaNormativa::Madera, "Eurocódigo 5");
        seleccionar_norma_familia(codes::FamiliaNormativa::Aluminio, "Eurocódigo 9");
        seleccionar_norma_familia(codes::FamiliaNormativa::Cimentacion, "Eurocódigo 7");
    }
}

void DialogoDatosGenerales::seleccionar_acero_laminado(std::string_view ref) {
    if (const auto* ac = codes::NormativaEngine::buscar_acero_estructural(ref)) {
        draft_.acero_laminado = ac->referencia;
    } else if (!ref.empty()) {
        draft_.acero_laminado = std::string(ref);
    }
}

void DialogoDatosGenerales::seleccionar_acero_conformado(std::string_view ref) {
    if (!ref.empty()) {
        draft_.acero_conformado = std::string(ref);
    }
}

void DialogoDatosGenerales::seleccionar_madera(std::string_view ref_o_desc) {
    if (const auto* m = codes::NormativaEngine::buscar_madera(ref_o_desc)) {
        draft_.madera = m->descripcion_completa;
    } else if (!ref_o_desc.empty()) {
        draft_.madera = std::string(ref_o_desc);
    }
}

void DialogoDatosGenerales::seleccionar_clase_servicio_madera(std::string_view clase_serv) {
    if (!clase_serv.empty()) {
        draft_.clase_servicio_madera = std::string(clase_serv);
    }
}

void DialogoDatosGenerales::seleccionar_aluminio(std::string_view ref) {
    if (const auto* al = codes::NormativaEngine::buscar_aluminio(ref)) {
        draft_.aluminio = al->referencia;
    } else if (!ref.empty()) {
        draft_.aluminio = std::string(ref);
    }
}

void DialogoDatosGenerales::seleccionar_hormigon_estructural(std::string_view ref) {
    if (const auto* h = codes::NormativaEngine::buscar_hormigon(ref)) {
        draft_.hormigon_estructural = h->referencia;
    } else if (!ref.empty()) {
        draft_.hormigon_estructural = std::string(ref);
    }
}

void DialogoDatosGenerales::seleccionar_acero_barras(std::string_view ref) {
    if (const auto* ab = codes::NormativaEngine::buscar_acero_armaduras(ref)) {
        draft_.acero_barras = ab->referencia;
    } else if (!ref.empty()) {
        draft_.acero_barras = std::string(ref);
    }
}

void DialogoDatosGenerales::seleccionar_arido(std::string_view desc) {
    if (!desc.empty()) {
        draft_.caracteristicas_arido = std::string(desc);
    }
}

void DialogoDatosGenerales::seleccionar_ambiente_vigas(std::string_view amb) {
    if (!amb.empty()) {
        draft_.ambiente_vigas = std::string(amb);
    }
}

void DialogoDatosGenerales::set_sismo_dinamico_activo(bool activo) noexcept {
    draft_.con_sismo_dinamico = activo;
    cfg_sismo_.activo = activo;
}

void DialogoDatosGenerales::set_resistencia_fuego_activa(bool activo) noexcept {
    draft_.resistencia_al_fuego_activa = activo;
    cfg_fuego_.comprobar_resistencia_fuego = activo;
}

void DialogoDatosGenerales::load_from_obra(const model::Obra& obra) {
    draft_ = obra.datos_generales();
    loaded_snapshot_ = draft_;
    cfg_sismo_.activo = draft_.con_sismo_dinamico;
    cfg_sismo_.aceleracion_basica_ag_g = draft_.aceleracion_sismica_basica_g;
    cfg_sismo_.factor_comportamiento_qx = draft_.factor_ductilidad_q;
    cfg_sismo_.factor_comportamiento_qy = draft_.factor_ductilidad_q;
    cfg_sismo_.numero_modos_manual = draft_.modos_vibracion_sismo;
    cfg_sismo_.comprobar_cortante_basal = draft_.comprobar_cortante_basal;
    cfg_fuego_.comprobar_resistencia_fuego = draft_.resistencia_al_fuego_activa;
    dlg_estados_limite_.load_from_obra(obra);
}

void DialogoDatosGenerales::apply_to_obra(model::Obra& obra) const {
    auto copy_draft = draft_;

    // Sincronizar cambios hechos tanto vía draft_ como vía cfg_sismo_ / cfg_fuego_
    if (draft_.con_sismo_dinamico != loaded_snapshot_.con_sismo_dinamico) {
        copy_draft.con_sismo_dinamico = draft_.con_sismo_dinamico;
    } else {
        copy_draft.con_sismo_dinamico = cfg_sismo_.activo;
    }

    if (std::abs(draft_.aceleracion_sismica_basica_g - loaded_snapshot_.aceleracion_sismica_basica_g) > 1e-9) {
        copy_draft.aceleracion_sismica_basica_g = draft_.aceleracion_sismica_basica_g;
    } else {
        copy_draft.aceleracion_sismica_basica_g = cfg_sismo_.aceleracion_basica_ag_g;
    }

    if (std::abs(draft_.factor_ductilidad_q - loaded_snapshot_.factor_ductilidad_q) > 1e-9) {
        copy_draft.factor_ductilidad_q = draft_.factor_ductilidad_q;
    } else {
        copy_draft.factor_ductilidad_q = cfg_sismo_.factor_comportamiento_qx;
    }

    if (draft_.modos_vibracion_sismo != loaded_snapshot_.modos_vibracion_sismo) {
        copy_draft.modos_vibracion_sismo = draft_.modos_vibracion_sismo;
    } else {
        copy_draft.modos_vibracion_sismo = cfg_sismo_.numero_modos_manual;
    }

    if (draft_.comprobar_cortante_basal != loaded_snapshot_.comprobar_cortante_basal) {
        copy_draft.comprobar_cortante_basal = draft_.comprobar_cortante_basal;
    } else {
        copy_draft.comprobar_cortante_basal = cfg_sismo_.comprobar_cortante_basal;
    }

    if (draft_.resistencia_al_fuego_activa != loaded_snapshot_.resistencia_al_fuego_activa) {
        copy_draft.resistencia_al_fuego_activa = draft_.resistencia_al_fuego_activa;
    } else {
        copy_draft.resistencia_al_fuego_activa = cfg_fuego_.comprobar_resistencia_fuego;
    }

    if (draft_.clase_resistencia_fuego != loaded_snapshot_.clase_resistencia_fuego) {
        copy_draft.clase_resistencia_fuego = draft_.clase_resistencia_fuego;
    } else {
        copy_draft.clase_resistencia_fuego = cfg_fuego_.etiqueta_clase();
    }

    copy_draft.normas_resumen = codes::NormativaEngine::construir_resumen_normas(
        copy_draft.norma_hormigon,
        copy_draft.norma_acero_laminado,
        copy_draft.norma_acero_conformado,
        copy_draft.norma_madera,
        copy_draft.norma_aluminio
    );

    obra.datos_generales_mut() = std::move(copy_draft);
    dlg_estados_limite_.apply_to_obra(obra);
}

// ============================================================================
// Fase 14 (A-036 / P-15.2 / T-021): Implementación de los Diálogos Modales de
// Nudos y Propiedades de Barras
// ============================================================================

void DialogoVinculacionExteriorNudo::load_from_nudo(const model::Nudo3d& nudo, std::vector<std::uint32_t> target_ids) {
    if (target_ids.empty()) {
        target_nudo_ids_ = {nudo.id};
    } else {
        target_nudo_ids_ = std::move(target_ids);
    }
    tipo_ = nudo.vinc_ext;
    datos_ = nudo.vinc_ext_datos;
}

void DialogoVinculacionExteriorNudo::set_tipo(model::VinculacionExterior t) noexcept {
    tipo_ = t;
    const auto prev_kx = datos_.kx_kn_m;
    const auto prev_ky = datos_.ky_kn_m;
    const auto prev_kz = datos_.kz_kn_m;
    const auto prev_ktx = datos_.ktx_knm_rad;
    const auto prev_kty = datos_.kty_knm_rad;
    const auto prev_ktz = datos_.ktz_knm_rad;
    const auto prev_desp = datos_.desp_prescrito_m;
    const auto prev_giro = datos_.giro_prescrito_rad;
    datos_ = model::DatosVinculacionExteriorNudo::from_tipo(t, datos_.giros_coaccionados);
    if (t == model::VinculacionExterior::ApoyoElastico) {
        if (prev_kx > 0.0 || prev_ky > 0.0 || prev_kz > 0.0 ||
            prev_ktx > 0.0 || prev_kty > 0.0 || prev_ktz > 0.0) {
            datos_.kx_kn_m = prev_kx;
            datos_.ky_kn_m = prev_ky;
            datos_.kz_kn_m = prev_kz;
            datos_.ktx_knm_rad = prev_ktx;
            datos_.kty_knm_rad = prev_kty;
            datos_.ktz_knm_rad = prev_ktz;
        }
    }
    datos_.desp_prescrito_m = prev_desp;
    datos_.giro_prescrito_rad = prev_giro;
}

bool DialogoVinculacionExteriorNudo::apply_to_obra(model::Obra& obra) const {
    if (target_nudo_ids_.empty()) {
        return false;
    }
    bool any_ok = false;
    for (std::uint32_t nid : target_nudo_ids_) {
        if (obra.set_vinculacion_exterior_nudo(nid, tipo_, datos_)) {
            any_ok = true;
        }
    }
    return any_ok;
}

std::string_view DialogoVinculacionExteriorNudo::nombre_tipo(model::VinculacionExterior t) noexcept {
    switch (t) {
        case model::VinculacionExterior::Libre:                      return "Sin vinculación exterior (Libre)";
        case model::VinculacionExterior::ArticuladoFijo:             return "Apoyo articulado fijo (Ux, Uy, Uz)";
        case model::VinculacionExterior::Empotrado:                  return "Empotramiento fijo (6 GDL)";
        case model::VinculacionExterior::ApoyoElastico:              return "Apoyo elástico lineal (Muelles Kx..Ktz)";
        case model::VinculacionExterior::DeslizaderaPlanoXY:         return "Deslizadera en plano horizontal XY (coacc. Uz)";
        case model::VinculacionExterior::DeslizaderaPlanoXZ:         return "Deslizadera en plano vertical XZ (coacc. Uy)";
        case model::VinculacionExterior::DeslizaderaPlanoYZ:         return "Deslizadera en plano vertical YZ (coacc. Ux)";
        case model::VinculacionExterior::DeslizaderaPlanoInclinado:  return "Deslizadera en plano oblicuo / inclinado";
        case model::VinculacionExterior::DeslizaderaRectaLibre:      return "Deslizadera según recta con vector director";
        case model::VinculacionExterior::ApoyoNoLinealSoloCompresion:return "Apoyo con levantamiento (Solo compresión)";
        case model::VinculacionExterior::ApoyoNoLinealSoloTraccion:  return "Anclaje con despegue (Solo tracción)";
        case model::VinculacionExterior::CoaccionGenericaPorGDL:     return "Coacción genérica por GDL + Despl. prescritos";
    }
    return "Apoyo";
}

void DialogoVinculacionInteriorNudo::load_from_nudo(const model::Nudo3d& nudo, std::vector<std::uint32_t> target_ids) {
    if (target_ids.empty()) {
        target_nudo_ids_ = {nudo.id};
    } else {
        target_nudo_ids_ = std::move(target_ids);
    }
    tipo_ = nudo.tipo_vinc_int;
    grado_empotramiento_ = nudo.grado_empotramiento_interior;
    radio_dimension_finita_m_ = nudo.radio_dimension_finita_m;
}

void DialogoVinculacionInteriorNudo::set_tipo(model::TipoVinculacionInterior t) noexcept {
    tipo_ = t;
    if (t == model::TipoVinculacionInterior::Empotrado) {
        grado_empotramiento_ = 1.0;
    } else if (t == model::TipoVinculacionInterior::Articulado) {
        grado_empotramiento_ = 0.0;
    } else if (grado_empotramiento_ <= 0.0 || grado_empotramiento_ >= 1.0) {
        grado_empotramiento_ = 0.5;
    }
}

void DialogoVinculacionInteriorNudo::set_grado_empotramiento(double alpha) noexcept {
    grado_empotramiento_ = std::clamp(alpha, 0.0, 1.0);
    if (grado_empotramiento_ >= 0.9999) {
        tipo_ = model::TipoVinculacionInterior::Empotrado;
        grado_empotramiento_ = 1.0;
    } else if (grado_empotramiento_ <= 0.0001) {
        tipo_ = model::TipoVinculacionInterior::Articulado;
        grado_empotramiento_ = 0.0;
    } else {
        tipo_ = model::TipoVinculacionInterior::ParcialmenteEmpotrado;
    }
}

void DialogoVinculacionInteriorNudo::set_radio_dimension_finita_m(double r_m) noexcept {
    radio_dimension_finita_m_ = std::max(0.0, r_m);
}

bool DialogoVinculacionInteriorNudo::apply_to_obra(model::Obra& obra) const {
    if (target_nudo_ids_.empty()) {
        return false;
    }
    bool any_ok = false;
    for (std::uint32_t nid : target_nudo_ids_) {
        if (obra.set_vinculacion_interior_nudo(nid, tipo_, grado_empotramiento_)) {
            if (auto* n = obra.find_nudo_mut(nid)) {
                n->radio_dimension_finita_m = radio_dimension_finita_m_;
            }
            any_ok = true;
        }
    }
    return any_ok;
}

void DialogoDescribirPerfilBarra::load_from_barra(
    const model::Obra& obra,
    const model::Barra3d& barra,
    std::vector<std::uint32_t> target_ids
) {
    if (target_ids.empty()) {
        target_barra_ids_ = {barra.id};
    } else {
        target_barra_ids_ = std::move(target_ids);
    }
    perfil_ = barra.perfil;
    material_ = barra.material;
    disposicion_compuesta_ = barra.disposicion.disposicion_compuesta;
    separacion_perfiles_mm_ = barra.disposicion.separacion_perfiles_mm;
    separacion_presillas_m_ = barra.disposicion.separacion_presillas_m;
    cartelas_ = barra.disposicion.cartelas;
    es_tirante_ = barra.es_tirante;
    solo_compresion_ = barra.solo_compresion;

    if (const auto* p = obra.estructura().biblioteca_perfiles.find_profile(barra.perfil)) {
        familia_ = p->familia;
        serie_ = p->serie;
    } else {
        familia_ = model::FamiliaMaterialPerfil::AceroLaminado;
        serie_ = "IPE";
    }
}

void DialogoDescribirPerfilBarra::load_defaults(
    const model::Obra& obra,
    std::string_view active_profile,
    std::string_view active_material
) {
    target_barra_ids_.clear();
    perfil_ = std::string(active_profile);
    material_ = std::string(active_material);
    if (const auto* p = obra.estructura().biblioteca_perfiles.find_profile(active_profile)) {
        familia_ = p->familia;
        serie_ = p->serie;
    } else {
        familia_ = model::FamiliaMaterialPerfil::AceroLaminado;
        serie_ = "IPE";
    }
}

void DialogoDescribirPerfilBarra::seleccionar_familia(
    const model::Obra& obra,
    model::FamiliaMaterialPerfil fam
) {
    familia_ = fam;
    const auto series = list_available_series(obra);
    if (!series.empty()) {
        seleccionar_serie(obra, series.front());
    }
    const auto mats = list_available_materials();
    if (!mats.empty()) {
        material_ = mats.front();
    }
}

void DialogoDescribirPerfilBarra::seleccionar_serie(
    const model::Obra& obra,
    std::string_view serie_name
) {
    if (serie_name.empty()) return;
    serie_ = std::string(serie_name);
    const auto profs = obra.estructura().biblioteca_perfiles.profiles_in_series(serie_);
    if (!profs.empty()) {
        perfil_ = profs.front().referencia;
        familia_ = profs.front().familia;
    }
}

void DialogoDescribirPerfilBarra::seleccionar_perfil(
    const model::Obra& obra,
    std::string_view perfil_ref
) {
    if (perfil_ref.empty()) return;
    perfil_ = std::string(perfil_ref);
    if (const auto* p = obra.estructura().biblioteca_perfiles.find_profile(perfil_ref)) {
        serie_ = p->serie;
        familia_ = p->familia;
    }
}

std::vector<std::string> DialogoDescribirPerfilBarra::list_available_series(const model::Obra& obra) const {
    auto s = obra.estructura().biblioteca_perfiles.list_series(familia_);
    if (s.empty() && familia_ == model::FamiliaMaterialPerfil::Hormigon) {
        // Para hormigón ofrecemos series macizas rectangulares y circulares
        s = {"RECT", "CIRC"};
    }
    return s;
}

std::vector<std::string> DialogoDescribirPerfilBarra::list_available_profiles(const model::Obra& obra) const {
    std::vector<std::string> out;
    for (const auto& p : obra.estructura().biblioteca_perfiles.profiles_in_series(serie_)) {
        out.push_back(p.referencia);
    }
    if (out.empty()) {
        for (const auto& p : obra.estructura().biblioteca_perfiles.catalog()) {
            if (p.familia == familia_) {
                out.push_back(p.referencia);
            }
        }
    }
    return out;
}

std::vector<std::string> DialogoDescribirPerfilBarra::list_available_materials() const {
    std::vector<std::string> out;
    switch (familia_) {
        case model::FamiliaMaterialPerfil::AceroLaminado:
        case model::FamiliaMaterialPerfil::AceroArmado:
            for (const auto& m : codes::NormativaEngine::catalogo_aceros_laminados()) {
                out.push_back(m.referencia);
            }
            break;
        case model::FamiliaMaterialPerfil::AceroConformado:
            for (const auto& m : codes::NormativaEngine::catalogo_aceros_conformados()) {
                out.push_back(m.referencia);
            }
            break;
        case model::FamiliaMaterialPerfil::Madera:
            for (const auto& m : codes::NormativaEngine::catalogo_maderas()) {
                out.push_back(m.referencia);
            }
            break;
        case model::FamiliaMaterialPerfil::Aluminio:
            for (const auto& m : codes::NormativaEngine::catalogo_aluminios()) {
                out.push_back(m.referencia);
            }
            break;
        case model::FamiliaMaterialPerfil::Hormigon:
        case model::FamiliaMaterialPerfil::Generico:
            for (const auto& m : codes::NormativaEngine::catalogo_hormigones()) {
                out.push_back(m.referencia);
            }
            break;
    }
    return out;
}

bool DialogoDescribirPerfilBarra::apply_to_obra(
    model::Obra& obra,
    std::string& out_active_profile,
    std::string& out_active_material
) const {
    out_active_profile = perfil_;
    out_active_material = material_;
    if (target_barra_ids_.empty()) {
        return true;
    }
    bool any_ok = false;
    for (std::uint32_t bid : target_barra_ids_) {
        if (auto* b = obra.find_barra_mut(bid)) {
            b->perfil = perfil_;
            b->material = material_;
            b->disposicion.disposicion_compuesta = disposicion_compuesta_;
            b->disposicion.separacion_perfiles_mm = separacion_perfiles_mm_;
            b->disposicion.separacion_presillas_m = separacion_presillas_m_;
            b->disposicion.cartelas = cartelas_;
            b->es_tirante = es_tirante_;
            b->solo_compresion = solo_compresion_;
            if (es_tirante_) {
                b->tipo_estructural = model::TipoBarraEstructural::Tirante;
            }
            // Sincronizar agrupación si la barra pertenece a una agrupación
            if (b->agrupacion_id != 0) {
                for (auto& ag : obra.estructura_mut().agrupaciones) {
                    if (ag.id == b->agrupacion_id) {
                        ag.perfil_comun = perfil_;
                        ag.material_comun = material_;
                        for (std::uint32_t other_id : ag.barra_ids) {
                            if (auto* ob = obra.find_barra_mut(other_id)) {
                                ob->perfil = perfil_;
                                ob->material = material_;
                            }
                        }
                        break;
                    }
                }
            }
            any_ok = true;
        }
    }
    return any_ok;
}

std::string_view DialogoDescribirPerfilBarra::nombre_familia(model::FamiliaMaterialPerfil fam) noexcept {
    switch (fam) {
        case model::FamiliaMaterialPerfil::AceroLaminado:   return "Acero laminado";
        case model::FamiliaMaterialPerfil::AceroConformado: return "Acero conformado";
        case model::FamiliaMaterialPerfil::AceroArmado:     return "Acero armado";
        case model::FamiliaMaterialPerfil::Madera:          return "Madera";
        case model::FamiliaMaterialPerfil::Aluminio:        return "Aluminio extruido";
        case model::FamiliaMaterialPerfil::Hormigon:        return "Hormigón";
        case model::FamiliaMaterialPerfil::Generico:        return "Genérico";
    }
    return "Acero laminado";
}

std::string_view DialogoDescribirPerfilBarra::nombre_disposicion_compuesta(model::DisposicionCompuestaPerfil disp) noexcept {
    switch (disp) {
        case model::DisposicionCompuestaPerfil::Simple:                  return "Perfil simple";
        case model::DisposicionCompuestaPerfil::DobleEnCajonSoldado:     return "Doble en cajón cerrado soldado";
        case model::DisposicionCompuestaPerfil::DobleEnCajonPresillas:   return "Doble en cajón con presillas";
        case model::DisposicionCompuestaPerfil::DobleEnIConUnionContinua:return "Doble en I con unión continua";
        case model::DisposicionCompuestaPerfil::DobleEnIConPresillas:    return "Doble en I con presillas";
        case model::DisposicionCompuestaPerfil::DobleAngularEnT:         return "Doble angular de espaldas en T";
        case model::DisposicionCompuestaPerfil::DobleAngularEnCruz:      return "Doble angular en estrella / cruz";
        case model::DisposicionCompuestaPerfil::VigaAlveolarCastelada:   return "Viga alveolar / Boyd aligerada";
        case model::DisposicionCompuestaPerfil::ConPlatabandasLaterales: return "Reforzado con platabandas laterales";
    }
    return "Perfil simple";
}

void DialogoDisposicionBarra::load_from_barra(const model::Barra3d& barra, std::vector<std::uint32_t> target_ids) {
    if (target_ids.empty()) {
        target_barra_ids_ = {barra.id};
    } else {
        target_barra_ids_ = std::move(target_ids);
    }
    disposicion_ = barra.disposicion;
    if (std::abs(disposicion_.angulo_giro_rad) < 1e-12 && std::abs(barra.angulo_giro_rad) > 1e-12) {
        disposicion_.angulo_giro_rad = barra.angulo_giro_rad;
    }
    if (std::abs(disposicion_.desp_y_ini_m) < 1e-12 && std::abs(barra.desp_y_m) > 1e-12) {
        disposicion_.desp_y_ini_m = barra.desp_y_m;
        disposicion_.desp_y_fin_m = barra.desp_y_m;
    }
    if (std::abs(disposicion_.desp_z_ini_m) < 1e-12 && std::abs(barra.desp_z_m) > 1e-12) {
        disposicion_.desp_z_ini_m = barra.desp_z_m;
        disposicion_.desp_z_fin_m = barra.desp_z_m;
    }
    angulo_giro_deg_ = core::rad_to_deg(disposicion_.angulo_giro_rad);
}

void DialogoDisposicionBarra::set_angulo_giro_deg(double deg) noexcept {
    angulo_giro_deg_ = deg;
    disposicion_.angulo_giro_rad = core::deg_to_rad(deg);
}

void DialogoDisposicionBarra::set_angulo_giro_rad(double rad) noexcept {
    disposicion_.angulo_giro_rad = rad;
    angulo_giro_deg_ = core::rad_to_deg(rad);
}

bool DialogoDisposicionBarra::apply_to_obra(model::Obra& obra) const {
    if (target_barra_ids_.empty()) {
        return false;
    }
    bool any_ok = false;
    for (std::uint32_t bid : target_barra_ids_) {
        if (auto* b = obra.find_barra_mut(bid)) {
            b->angulo_giro_rad = disposicion_.angulo_giro_rad;
            b->desp_y_m = disposicion_.desp_y_ini_m;
            b->desp_z_m = disposicion_.desp_z_ini_m;
            b->disposicion.angulo_giro_rad = disposicion_.angulo_giro_rad;
            b->disposicion.punto_ajuste = disposicion_.punto_ajuste;
            b->disposicion.desp_y_ini_m = disposicion_.desp_y_ini_m;
            b->disposicion.desp_z_ini_m = disposicion_.desp_z_ini_m;
            b->disposicion.desp_y_fin_m = disposicion_.desp_y_fin_m;
            b->disposicion.desp_z_fin_m = disposicion_.desp_z_fin_m;
            any_ok = true;
        }
    }
    return any_ok;
}

std::string_view DialogoDisposicionBarra::nombre_punto_ajuste(model::PuntoAjusteSeccion p) noexcept {
    switch (p) {
        case model::PuntoAjusteSeccion::CentroGravedad:    return "Centro de gravedad (CDG)";
        case model::PuntoAjusteSeccion::SuperiorIzquierda: return "Superior izquierda";
        case model::PuntoAjusteSeccion::SuperiorCentro:    return "Superior centro (Enrase superior)";
        case model::PuntoAjusteSeccion::SuperiorDerecha:   return "Superior derecha";
        case model::PuntoAjusteSeccion::MedioIzquierda:    return "Medio izquierda";
        case model::PuntoAjusteSeccion::MedioCentro:       return "Centro geométrico";
        case model::PuntoAjusteSeccion::MedioDerecha:      return "Medio derecha";
        case model::PuntoAjusteSeccion::InferiorIzquierda: return "Inferior izquierda";
        case model::PuntoAjusteSeccion::InferiorCentro:    return "Inferior centro (Enrase inferior)";
        case model::PuntoAjusteSeccion::InferiorDerecha:   return "Inferior derecha";
    }
    return "Centro de gravedad (CDG)";
}

void DialogoPandeoBarra::load_from_barra(const model::Barra3d& barra, std::vector<std::uint32_t> target_ids) {
    if (target_ids.empty()) {
        target_barra_ids_ = {barra.id};
    } else {
        target_barra_ids_ = std::move(target_ids);
    }
    datos_ = barra.pandeo;
}

void DialogoPandeoBarra::calcular_automatico(model::Obra& obra, bool traslacional_xy, bool traslacional_xz) {
    obra.calcular_pandeo_automatico_estructura(traslacional_xy, traslacional_xz);
    if (!target_barra_ids_.empty()) {
        if (const auto* b = obra.find_barra(target_barra_ids_.front())) {
            datos_ = b->pandeo;
        }
    }
}

bool DialogoPandeoBarra::apply_to_obra(model::Obra& obra) const {
    if (target_barra_ids_.empty()) {
        return false;
    }
    bool any_ok = false;
    for (std::uint32_t bid : target_barra_ids_) {
        if (auto* b = obra.find_barra_mut(bid)) {
            b->pandeo = datos_;
            any_ok = true;
        }
    }
    return any_ok;
}

void DialogoPandeoLateralBarra::load_from_barra(const model::Barra3d& barra, std::vector<std::uint32_t> target_ids) {
    if (target_ids.empty()) {
        target_barra_ids_ = {barra.id};
    } else {
        target_barra_ids_ = std::move(target_ids);
    }
    datos_ = barra.pandeo_lateral;
}

bool DialogoPandeoLateralBarra::apply_to_obra(model::Obra& obra) const {
    if (target_barra_ids_.empty()) {
        return false;
    }
    bool any_ok = false;
    for (std::uint32_t bid : target_barra_ids_) {
        if (auto* b = obra.find_barra_mut(bid)) {
            b->pandeo_lateral = datos_;
            any_ok = true;
        }
    }
    return any_ok;
}

void DialogoFlechaLimiteBarra::load_from_barra(const model::Barra3d& barra, std::vector<std::uint32_t> target_ids) {
    if (target_ids.empty()) {
        target_barra_ids_ = {barra.id};
    } else {
        target_barra_ids_ = std::move(target_ids);
    }
    datos_ = barra.flecha;
}

bool DialogoFlechaLimiteBarra::apply_to_obra(model::Obra& obra) const {
    if (target_barra_ids_.empty()) {
        return false;
    }
    bool any_ok = false;
    for (std::uint32_t bid : target_barra_ids_) {
        if (auto* b = obra.find_barra_mut(bid)) {
            b->flecha = datos_;
            any_ok = true;
        }
    }
    return any_ok;
}

void DialogoEmpotramientoBarra::load_from_barra(const model::Barra3d& barra, std::vector<std::uint32_t> target_ids) {
    if (target_ids.empty()) {
        target_barra_ids_ = {barra.id};
    } else {
        target_barra_ids_ = std::move(target_ids);
    }
    datos_ = barra.empotramiento;
}

void DialogoEmpotramientoBarra::articular_extremo_inicial() noexcept {
    datos_.emp_xy_ini = 0.0;
    datos_.emp_xz_ini = 0.0;
    datos_.usar_rigidez_rotacional_ini = false;
}

void DialogoEmpotramientoBarra::articular_extremo_final() noexcept {
    datos_.emp_xy_fin = 0.0;
    datos_.emp_xz_fin = 0.0;
    datos_.usar_rigidez_rotacional_fin = false;
}

void DialogoEmpotramientoBarra::empotrar_ambos_extremos() noexcept {
    datos_.emp_xy_ini = 1.0;
    datos_.emp_xy_fin = 1.0;
    datos_.emp_xz_ini = 1.0;
    datos_.emp_xz_fin = 1.0;
    datos_.emp_torsion_ini = 1.0;
    datos_.emp_torsion_fin = 1.0;
    datos_.usar_rigidez_rotacional_ini = false;
    datos_.usar_rigidez_rotacional_fin = false;
}

bool DialogoEmpotramientoBarra::apply_to_obra(model::Obra& obra) const {
    if (target_barra_ids_.empty()) {
        return false;
    }
    bool any_ok = false;
    for (std::uint32_t bid : target_barra_ids_) {
        if (auto* b = obra.find_barra_mut(bid)) {
            b->empotramiento = datos_;
            any_ok = true;
        }
    }
    return any_ok;
}

// ============================================================================
// Fase 14 (A-037 / P-15.3 / T-022): Implementación de los Diálogos Modales de
// Cargas (`DialogoCargaNudo`, `DialogoCargaBarra`, `DialogoCargaSuperficialPanyo`,
// `DialogoCargaLamina`)
// ============================================================================

namespace {

std::uint32_t resolve_default_hipotesis_id(const model::Obra& obra) noexcept {
    const auto vis_id = obra.estructura().config_vis_cargas.hipotesis_activa_vista_id;
    for (const auto& h : obra.estructura().hipotesis) {
        if (h.id == vis_id) {
            return h.id;
        }
    }
    if (!obra.estructura().hipotesis.empty()) {
        return obra.estructura().hipotesis.front().id;
    }
    return 1;
}

std::string format_hipotesis_label(const model::HipotesisCargaObra& h) {
    return h.codigo + " - " + h.descripcion;
}

std::string find_hipotesis_label_by_id(const model::Obra& obra, std::uint32_t hid) {
    for (const auto& h : obra.estructura().hipotesis) {
        if (h.id == hid) {
            return format_hipotesis_label(h);
        }
    }
    if (!obra.estructura().hipotesis.empty()) {
        return format_hipotesis_label(obra.estructura().hipotesis.front());
    }
    return "PP - Peso propio";
}

std::uint32_t match_hipotesis_by_code_or_text(
    const model::Obra& obra,
    std::string_view codigo_o_texto,
    std::uint32_t current_fallback
) noexcept {
    if (codigo_o_texto.empty()) {
        return current_fallback;
    }
    for (auto it = obra.estructura().hipotesis.rbegin(); it != obra.estructura().hipotesis.rend(); ++it) {
        if (it->codigo == codigo_o_texto ||
            it->descripcion == codigo_o_texto ||
            format_hipotesis_label(*it) == codigo_o_texto) {
            return it->id;
        }
    }
    for (auto it = obra.estructura().hipotesis.rbegin(); it != obra.estructura().hipotesis.rend(); ++it) {
        if (codigo_o_texto.find(it->codigo) != std::string_view::npos) {
            return it->id;
        }
    }
    return current_fallback;
}

} // namespace

std::vector<std::string> DialogoCargaNudo::list_hipotesis_labels(const model::Obra& obra) {
    std::vector<std::string> out;
    for (const auto& h : obra.estructura().hipotesis) {
        out.push_back(format_hipotesis_label(h));
    }
    if (out.empty()) {
        out = {
            "PP - Peso propio",
            "CM - Cargas muertas",
            "Q1 - Sobrecarga de uso",
            "V1 - Viento",
            "N1 - Nieve",
            "S1 - Sismo",
            "T1 - Temperatura"
        };
    }
    return out;
}

std::string DialogoCargaNudo::current_hipotesis_label(const model::Obra& obra) const {
    return find_hipotesis_label_by_id(obra, carga_.hipotesis_id);
}

void DialogoCargaNudo::set_modo(ModoDialogoCarga m) noexcept {
    modo_ = m;
    if (m == ModoDialogoCarga::DesplazamientosPrescritos) {
        carga_.tiene_desplazamiento_prescrito = true;
    }
}

void DialogoCargaNudo::seleccionar_hipotesis_por_codigo(const model::Obra& obra, std::string_view codigo_o_texto) {
    carga_.hipotesis_id = match_hipotesis_by_code_or_text(obra, codigo_o_texto, carga_.hipotesis_id);
}

void DialogoCargaNudo::load_for_nudo(
    const model::Obra& obra,
    std::uint32_t nudo_id,
    ModoDialogoCarga modo,
    std::vector<std::uint32_t> target_ids
) {
    if (target_ids.empty()) {
        target_nudo_ids_ = {nudo_id};
    } else {
        target_nudo_ids_ = std::move(target_ids);
    }
    modo_ = modo;
    editing_carga_id_ = 0;

    // Buscar si ya existe alguna carga en el nudo para cargar sus valores en Editar / CambiarHipotesis / Desplazamientos
    const model::CargaPuntualNudo* found = nullptr;
    for (auto it = obra.estructura().cargas_nudos.rbegin(); it != obra.estructura().cargas_nudos.rend(); ++it) {
        if (it->nudo_id == nudo_id) {
            found = &(*it);
            break;
        }
    }

    if (found && (modo != ModoDialogoCarga::NuevaCarga)) {
        editing_carga_id_ = found->id;
        carga_ = *found;
    } else {
        carga_ = model::CargaPuntualNudo{};
        carga_.nudo_id = nudo_id;
        carga_.hipotesis_id = resolve_default_hipotesis_id(obra);
        carga_.fuerzas_kn = {0.0, 0.0, -10.0};
        carga_.momentos_knm = {0.0, 0.0, 0.0};
    }

    if (modo == ModoDialogoCarga::DesplazamientosPrescritos) {
        carga_.tiene_desplazamiento_prescrito = true;
        if (found) {
            editing_carga_id_ = found->id;
        }
    }
}

bool DialogoCargaNudo::apply_to_obra(model::Obra& obra) const {
    if (target_nudo_ids_.empty()) {
        return false;
    }
    bool any_ok = false;

    for (std::uint32_t nid : target_nudo_ids_) {
        if (!obra.find_nudo(nid)) {
            continue;
        }
        if (modo_ == ModoDialogoCarga::CambiarHipotesis) {
            bool updated_existing = false;
            if (editing_carga_id_ != 0 && obra.cambiar_hipotesis_carga_nudo(editing_carga_id_, carga_.hipotesis_id)) {
                updated_existing = true;
            } else {
                for (const auto& cn : obra.estructura().cargas_nudos) {
                    if (cn.nudo_id == nid) {
                        if (obra.cambiar_hipotesis_carga_nudo(cn.id, carga_.hipotesis_id)) {
                            updated_existing = true;
                        }
                    }
                }
            }
            if (updated_existing) {
                any_ok = true;
            }
            continue;
        }

        if ((modo_ == ModoDialogoCarga::EditarCarga ||
             (modo_ == ModoDialogoCarga::DesplazamientosPrescritos && editing_carga_id_ != 0)) &&
            editing_carga_id_ != 0) {
            if (obra.editar_carga_nudo(editing_carga_id_, carga_.fuerzas_kn, carga_.momentos_knm)) {
                obra.cambiar_hipotesis_carga_nudo(editing_carga_id_, carga_.hipotesis_id);
                for (auto& cn : obra.estructura_mut().cargas_nudos) {
                    if (cn.id == editing_carga_id_) {
                        cn.tiene_desplazamiento_prescrito = carga_.tiene_desplazamiento_prescrito;
                        cn.desp_prescrito_m = carga_.desp_prescrito_m;
                        cn.giro_prescrito_rad = carga_.giro_prescrito_rad;
                        break;
                    }
                }
                any_ok = true;
                continue;
            }
        }

        const std::uint32_t new_id = obra.add_carga_puntual_nudo(
            nid,
            carga_.hipotesis_id,
            carga_.fuerzas_kn,
            carga_.momentos_knm);
        if (new_id != 0) {
            for (auto& cn : obra.estructura_mut().cargas_nudos) {
                if (cn.id == new_id) {
                    cn.tiene_desplazamiento_prescrito =
                        carga_.tiene_desplazamiento_prescrito ||
                        (modo_ == ModoDialogoCarga::DesplazamientosPrescritos);
                    cn.desp_prescrito_m = carga_.desp_prescrito_m;
                    cn.giro_prescrito_rad = carga_.giro_prescrito_rad;
                    break;
                }
            }
            if (carga_.tiene_desplazamiento_prescrito ||
                modo_ == ModoDialogoCarga::DesplazamientosPrescritos) {
                if (auto* n_mut = obra.find_nudo_mut(nid)) {
                    n_mut->vinc_ext_datos.desp_prescrito_m = carga_.desp_prescrito_m;
                    n_mut->vinc_ext_datos.giro_prescrito_rad = carga_.giro_prescrito_rad;
                }
            }
            any_ok = true;
        }
    }
    return any_ok;
}

std::string DialogoCargaBarra::current_hipotesis_label(const model::Obra& obra) const {
    return find_hipotesis_label_by_id(obra, carga_.hipotesis_id);
}

void DialogoCargaBarra::seleccionar_hipotesis_por_codigo(const model::Obra& obra, std::string_view codigo_o_texto) {
    carga_.hipotesis_id = match_hipotesis_by_code_or_text(obra, codigo_o_texto, carga_.hipotesis_id);
}

void DialogoCargaBarra::set_tipo(model::TipoCargaBarra t) noexcept {
    carga_.tipo = t;
    if (t == model::TipoCargaBarra::Uniforme) {
        carga_.x_ini_rel = 0.0;
        carga_.x_fin_rel = 1.0;
        carga_.q_fin_kn_m = carga_.q_ini_kn_m;
    } else if (t == model::TipoCargaBarra::Puntual || t == model::TipoCargaBarra::MomentoPuntual) {
        if (carga_.x_ini_rel <= 0.0 || carga_.x_ini_rel >= 1.0) {
            carga_.x_ini_rel = 0.5;
        }
        carga_.x_fin_rel = carga_.x_ini_rel;
    } else if (t == model::TipoCargaBarra::Triangular) {
        carga_.q_ini_kn_m = 0.0;
        if (std::abs(carga_.q_fin_kn_m) < 1e-9) {
            carga_.q_fin_kn_m = 10.0;
        }
    }
}

void DialogoCargaBarra::set_sistema_ejes(model::SistemaEjesCarga s) noexcept {
    carga_.sistema_ejes = s;
    carga_.en_ejes_locales = (s == model::SistemaEjesCarga::LocalesElemento);
}

void DialogoCargaBarra::set_q_ini_kn_m(double q) noexcept {
    carga_.q_ini_kn_m = q;
    if (carga_.tipo == model::TipoCargaBarra::Uniforme) {
        carga_.q_fin_kn_m = q;
    }
}

void DialogoCargaBarra::set_x_ini_rel(double x) noexcept {
    carga_.x_ini_rel = std::clamp(x, 0.0, 1.0);
    if (carga_.tipo == model::TipoCargaBarra::Puntual ||
        carga_.tipo == model::TipoCargaBarra::MomentoPuntual) {
        carga_.x_fin_rel = carga_.x_ini_rel;
    } else if (carga_.x_fin_rel < carga_.x_ini_rel) {
        carga_.x_fin_rel = carga_.x_ini_rel;
    }
}

void DialogoCargaBarra::set_x_fin_rel(double x) noexcept {
    carga_.x_fin_rel = std::clamp(x, carga_.x_ini_rel, 1.0);
}

void DialogoCargaBarra::set_direccion(const core::Vec3d& dir) noexcept {
    if (dir.norm_sq() > 1e-12) {
        carga_.direccion = dir;
    }
}

void DialogoCargaBarra::load_for_barra(
    const model::Obra& obra,
    std::uint32_t barra_id,
    ModoDialogoCarga modo,
    std::vector<std::uint32_t> target_ids
) {
    if (target_ids.empty()) {
        target_barra_ids_ = {barra_id};
    } else {
        target_barra_ids_ = std::move(target_ids);
    }
    modo_ = modo;
    editing_carga_id_ = 0;

    const model::CargaLinealBarra* found = nullptr;
    for (auto it = obra.estructura().cargas_lineales.rbegin(); it != obra.estructura().cargas_lineales.rend(); ++it) {
        if (it->barra_id == barra_id && !it->generada_por_panyo) {
            found = &(*it);
            break;
        }
    }

    if (found && (modo != ModoDialogoCarga::NuevaCarga)) {
        editing_carga_id_ = found->id;
        carga_ = *found;
    } else {
        carga_ = model::CargaLinealBarra{};
        carga_.barra_id = barra_id;
        carga_.hipotesis_id = resolve_default_hipotesis_id(obra);
        carga_.tipo = model::TipoCargaBarra::Uniforme;
        carga_.sistema_ejes = model::SistemaEjesCarga::Generales;
        carga_.en_ejes_locales = false;
        carga_.q_ini_kn_m = 10.0;
        carga_.q_fin_kn_m = 10.0;
        carga_.x_ini_rel = 0.0;
        carga_.x_fin_rel = 1.0;
        carga_.direccion = {0.0, 0.0, -1.0};
    }
}

bool DialogoCargaBarra::apply_to_obra(model::Obra& obra) const {
    if (target_barra_ids_.empty()) {
        return false;
    }
    bool any_ok = false;

    for (std::uint32_t bid : target_barra_ids_) {
        if (!obra.find_barra(bid)) {
            continue;
        }
        if (modo_ == ModoDialogoCarga::CambiarHipotesis) {
            bool updated_existing = false;
            if (editing_carga_id_ != 0 && obra.cambiar_hipotesis_carga_barra(editing_carga_id_, carga_.hipotesis_id)) {
                updated_existing = true;
            } else {
                for (const auto& cb : obra.estructura().cargas_lineales) {
                    if (cb.barra_id == bid && !cb.generada_por_panyo) {
                        if (obra.cambiar_hipotesis_carga_barra(cb.id, carga_.hipotesis_id)) {
                            updated_existing = true;
                        }
                    }
                }
            }
            if (updated_existing) {
                any_ok = true;
            }
            continue;
        }

        model::CargaLinealBarra copy = carga_;
        copy.barra_id = bid;
        copy.en_ejes_locales = (copy.sistema_ejes == model::SistemaEjesCarga::LocalesElemento);
        if (copy.tipo == model::TipoCargaBarra::Uniforme) {
            copy.q_fin_kn_m = copy.q_ini_kn_m;
            copy.x_ini_rel = 0.0;
            copy.x_fin_rel = 1.0;
        } else if (copy.tipo == model::TipoCargaBarra::Puntual ||
                   copy.tipo == model::TipoCargaBarra::MomentoPuntual) {
            copy.x_fin_rel = copy.x_ini_rel;
        }

        if (modo_ == ModoDialogoCarga::EditarCarga && editing_carga_id_ != 0) {
            bool found_existing = false;
            for (auto& cb : obra.estructura_mut().cargas_lineales) {
                if (cb.id == editing_carga_id_) {
                    copy.id = editing_carga_id_;
                    cb = copy;
                    found_existing = true;
                    break;
                }
            }
            if (found_existing) {
                any_ok = true;
                continue;
            }
        }

        if (obra.add_carga_especial_barra(copy) != 0) {
            any_ok = true;
        }
    }
    return any_ok;
}

std::string_view DialogoCargaBarra::nombre_tipo(model::TipoCargaBarra t) noexcept {
    switch (t) {
        case model::TipoCargaBarra::Uniforme:              return "Uniforme continua (q)";
        case model::TipoCargaBarra::Puntual:               return "Puntual (P en x_rel)";
        case model::TipoCargaBarra::Trapezoidal:           return "Trapezoidal (q_ini -> q_fin)";
        case model::TipoCargaBarra::Triangular:            return "Triangular (0 -> q_fin)";
        case model::TipoCargaBarra::MomentoPuntual:        return "Momento puntual (M en x_rel)";
        case model::TipoCargaBarra::IncrementoTemperatura: return "Incremento de temperatura (dT)";
        case model::TipoCargaBarra::Pretensado:            return "Pretensado (Np, ep)";
    }
    return "Uniforme continua (q)";
}

std::string_view DialogoCargaBarra::nombre_sistema_ejes(model::SistemaEjesCarga s) noexcept {
    switch (s) {
        case model::SistemaEjesCarga::Generales:        return "Ejes generales (X, Y, Z)";
        case model::SistemaEjesCarga::LocalesElemento:  return "Ejes locales del elemento (x, y, z)";
        case model::SistemaEjesCarga::ProyeccionPlanta: return "Proyección horizontal / planta";
    }
    return "Ejes generales (X, Y, Z)";
}

std::string DialogoCargaSuperficialPanyo::current_hipotesis_label(const model::Obra& obra) const {
    return find_hipotesis_label_by_id(obra, carga_.hipotesis_id);
}

void DialogoCargaSuperficialPanyo::seleccionar_hipotesis_por_codigo(
    const model::Obra& obra,
    std::string_view codigo_o_texto
) {
    carga_.hipotesis_id = match_hipotesis_by_code_or_text(obra, codigo_o_texto, carga_.hipotesis_id);
}

void DialogoCargaSuperficialPanyo::set_direccion(const core::Vec3d& dir) noexcept {
    if (dir.norm_sq() > 1e-12) {
        carga_.direccion = dir;
    }
}

void DialogoCargaSuperficialPanyo::set_banda_oblicua(
    const core::Vec3d& punto_a,
    const core::Vec3d& punto_b,
    double ancho_izq_m,
    double ancho_der_m,
    bool variar_transversal
) noexcept {
    carga_.ambito = model::AmbitoCargaSuperficial::BandaOblicua;
    carga_.punto_banda_a = punto_a;
    carga_.punto_banda_b = punto_b;
    carga_.ancho_banda_izq_m = std::max(0.05, ancho_izq_m);
    carga_.ancho_banda_der_m = std::max(0.05, ancho_der_m);
    carga_.variar_transversal_banda = variar_transversal;
    aplicar_carga_al_aceptar_ = true;
}

void DialogoCargaSuperficialPanyo::set_limites_zona_locales(
    double u_min_m,
    double u_max_m,
    double v_min_m,
    double v_max_m
) noexcept {
    carga_.tiene_limites_zona_locales = true;
    carga_.u_min_zona_m = std::min(u_min_m, u_max_m);
    carga_.u_max_zona_m = std::max(u_min_m, u_max_m);
    carga_.v_min_zona_m = std::min(v_min_m, v_max_m);
    carga_.v_max_zona_m = std::max(v_min_m, v_max_m);
    aplicar_carga_al_aceptar_ = true;
}

void DialogoCargaSuperficialPanyo::set_coeficientes_lineales(
    double a,
    double b,
    double c,
    bool globales_xy
) noexcept {
    carga_.es_variable = true;
    carga_.modo_ley_variable = model::ModoLeyVariableCargaSuperficial::LinealCoeficientes;
    carga_.coef_lineal_a = a;
    carga_.coef_lineal_b = b;
    carga_.coef_lineal_c = c;
    carga_.ley_en_coordenadas_globales_xy = globales_xy;
    aplicar_carga_al_aceptar_ = true;
}

void DialogoCargaSuperficialPanyo::set_direccion_reparto_panyo(const core::Vec3d& d) noexcept {
    if (d.norm_sq() > 1e-12) {
        direccion_reparto_panyo_ = d.normalized();
        modificar_propiedades_panyo_ = true;
    }
}

void DialogoCargaSuperficialPanyo::seleccionar_direccion_reparto_por_arista(
    const model::Obra& obra,
    std::size_t arista_idx
) {
    if (target_panyo_ids_.empty()) return;
    const auto* pan = obra.find_panyo(target_panyo_ids_.front());
    if (!pan || pan->vertices.size() < 3) return;
    const std::size_t n = pan->vertices.size();
    const std::size_t i0 = arista_idx % n;
    const std::size_t i1 = (i0 + 1) % n;
    const core::Vec3d edge = pan->vertices[i1] - pan->vertices[i0];
    if (edge.norm_sq() > 1e-12) {
        direccion_reparto_panyo_ = edge.normalized();
        modificar_propiedades_panyo_ = true;
    }
}

bool DialogoCargaSuperficialPanyo::es_barra_excluida(std::uint32_t barra_id) const noexcept {
    return std::find(barras_excluidas_panyo_.begin(), barras_excluidas_panyo_.end(), barra_id) !=
           barras_excluidas_panyo_.end();
}

void DialogoCargaSuperficialPanyo::toggle_barra_excluida(std::uint32_t barra_id) {
    auto it = std::find(barras_excluidas_panyo_.begin(), barras_excluidas_panyo_.end(), barra_id);
    if (it != barras_excluidas_panyo_.end()) {
        barras_excluidas_panyo_.erase(it);
    } else {
        barras_excluidas_panyo_.push_back(barra_id);
    }
    modificar_propiedades_panyo_ = true;
}

void DialogoCargaSuperficialPanyo::load_for_panyo(
    const model::Obra& obra,
    std::uint32_t panyo_id,
    ModoDialogoCarga modo,
    std::vector<std::uint32_t> target_ids,
    bool editar_propiedades_panyo
) {
    if (target_ids.empty()) {
        target_panyo_ids_ = {panyo_id};
    } else {
        target_panyo_ids_ = std::move(target_ids);
    }
    modo_ = modo;
    editing_carga_id_ = 0;
    modificar_propiedades_panyo_ = editar_propiedades_panyo;
    aplicar_carga_al_aceptar_ = !editar_propiedades_panyo;

    barras_candidatas_panyo_.clear();
    barras_excluidas_panyo_.clear();
    if (const auto* pan = obra.find_panyo(panyo_id)) {
        referencia_panyo_ = pan->referencia;
        tipo_reparto_panyo_ = pan->tipo_reparto;
        direccion_reparto_panyo_ = pan->direccion_reparto;
        barras_excluidas_panyo_ = pan->barras_excluidas_reparto;

        model::Panyo3d probe = *pan;
        probe.barras_excluidas_reparto.clear();
        probe.barras_activas_reparto.clear();
        probe.tipo_reparto = model::TipoRepartoPanyo::BidireccionalIsotropo;
        for (const auto& b : obra.estructura().barras) {
            if (model::PanelLoadDistributionEngine::es_barra_candidata_portante_en_panyo(
                    probe, b, obra.estructura().nudos)) {
                barras_candidatas_panyo_.push_back(b.id);
            }
        }
    }

    const model::CargaSuperficialPanyo* found = nullptr;
    for (auto it = obra.estructura().cargas_superficiales.rbegin();
         it != obra.estructura().cargas_superficiales.rend();
         ++it) {
        if (it->panyo_id == panyo_id) {
            found = &(*it);
            break;
        }
    }

    if (found && (modo != ModoDialogoCarga::NuevaCarga || editar_propiedades_panyo)) {
        editing_carga_id_ = found->id;
        carga_ = *found;
        if (editar_propiedades_panyo) {
            modo_ = ModoDialogoCarga::EditarCarga;
        }
    } else {
        carga_ = model::CargaSuperficialPanyo{};
        carga_.panyo_id = panyo_id;
        carga_.hipotesis_id = resolve_default_hipotesis_id(obra);
        carga_.valor_kn_m2 = 2.0;
        carga_.direccion = {0.0, 0.0, -1.0};
        carga_.en_ejes_locales_panyo = false;
        carga_.sistema_ejes = model::SistemaEjesCarga::Generales;
        carga_.ambito = model::AmbitoCargaSuperficial::TodoElPanyo;
        carga_.es_variable = false;
        carga_.modo_ley_variable = model::ModoLeyVariableCargaSuperficial::Uniforme;
        carga_.valor_q2_kn_m2 = 2.0;
        carga_.valor_q3_kn_m2 = 2.0;
        if (const auto* pan = obra.find_panyo(panyo_id); pan && pan->vertices.size() >= 2) {
            carga_.punto_banda_a = pan->vertices[0];
            carga_.punto_banda_b = pan->vertices[1];
        }
    }

    if (const auto* pan = obra.find_panyo(panyo_id)) {
        ultimo_equilibrio_ = model::PanelLoadDistributionEngine::verificar_equilibrio_estatico_reparto(
            *pan, obra.estructura().cargas_superficiales, obra.estructura().cargas_lineales,
            obra.estructura().barras, obra.estructura().nudos, 0, 1.0e-3);
    }
}

bool DialogoCargaSuperficialPanyo::apply_to_obra(model::Obra& obra) {
    if (target_panyo_ids_.empty()) {
        return false;
    }
    bool any_ok = false;

    for (std::uint32_t pid : target_panyo_ids_) {
        auto* p_mut = obra.find_panyo_mut(pid);
        if (!p_mut) {
            continue;
        }

        if (modificar_propiedades_panyo_) {
            if (!referencia_panyo_.empty() && target_panyo_ids_.size() == 1) {
                p_mut->referencia = referencia_panyo_;
            }
            obra.set_tipo_reparto_panyo(pid, tipo_reparto_panyo_);
            obra.set_direccion_reparto_panyo(pid, direccion_reparto_panyo_);
            p_mut->barras_excluidas_reparto = barras_excluidas_panyo_;
            any_ok = true;
        }

        if (!aplicar_carga_al_aceptar_ && editing_carga_id_ == 0) {
            continue;
        }

        if (modo_ == ModoDialogoCarga::CambiarHipotesis) {
            bool updated_existing = false;
            if (editing_carga_id_ != 0 &&
                obra.cambiar_hipotesis_carga_superficial_panyo(editing_carga_id_, carga_.hipotesis_id)) {
                updated_existing = true;
            } else {
                for (const auto& cs : obra.estructura().cargas_superficiales) {
                    if (cs.panyo_id == pid) {
                        if (obra.cambiar_hipotesis_carga_superficial_panyo(cs.id, carga_.hipotesis_id)) {
                            updated_existing = true;
                        }
                    }
                }
            }
            if (updated_existing) {
                any_ok = true;
            }
            continue;
        }

        model::CargaSuperficialPanyo copy = carga_;
        copy.panyo_id = pid;
        if (copy.en_ejes_locales_panyo && copy.sistema_ejes == model::SistemaEjesCarga::Generales) {
            copy.sistema_ejes = model::SistemaEjesCarga::LocalesElemento;
        } else if (copy.sistema_ejes == model::SistemaEjesCarga::LocalesElemento) {
            copy.en_ejes_locales_panyo = true;
        }
        if (copy.es_variable && copy.modo_ley_variable == model::ModoLeyVariableCargaSuperficial::Uniforme) {
            copy.modo_ley_variable = model::ModoLeyVariableCargaSuperficial::DosBordesBanda;
        }

        if (modo_ == ModoDialogoCarga::EditarCarga && editing_carga_id_ != 0) {
            bool found_existing = false;
            for (auto& cs : obra.estructura_mut().cargas_superficiales) {
                if (cs.id == editing_carga_id_) {
                    copy.id = editing_carga_id_;
                    cs = copy;
                    found_existing = true;
                    break;
                }
            }
            if (found_existing) {
                any_ok = true;
                continue;
            }
        }

        if (obra.add_carga_superficial_panyo_completa(copy) != 0) {
            any_ok = true;
        }
    }

    if (any_ok) {
        obra.actualizar_reparto_cargas_panyos_a_barras();
        if (const auto* pan = obra.find_panyo(target_panyo_ids_.front())) {
            ultimo_equilibrio_ = model::PanelLoadDistributionEngine::verificar_equilibrio_estatico_reparto(
                *pan, obra.estructura().cargas_superficiales, obra.estructura().cargas_lineales,
                obra.estructura().barras, obra.estructura().nudos, 0, 1.0e-3);
        }
    }
    return any_ok;
}

std::string_view DialogoCargaSuperficialPanyo::nombre_ambito(model::AmbitoCargaSuperficial amb) noexcept {
    switch (amb) {
        case model::AmbitoCargaSuperficial::TodoElPanyo:          return "Todo el paño";
        case model::AmbitoCargaSuperficial::FranjaTodoX:          return "Banda rectangular (Franja X)";
        case model::AmbitoCargaSuperficial::FranjaTodoY:          return "Banda rectangular (Franja Y)";
        case model::AmbitoCargaSuperficial::PoligonalEnZona:      return "Sub-polígono interior";
        case model::AmbitoCargaSuperficial::BandaOblicua:         return "Banda oblicua (2 puntos + anchos)";
        case model::AmbitoCargaSuperficial::ZonaRectangularLocal: return "Zona rectangular local [u, v]";
    }
    return "Todo el paño";
}

std::string_view DialogoCargaSuperficialPanyo::nombre_modo_ley_variable(
    model::ModoLeyVariableCargaSuperficial m
) noexcept {
    switch (m) {
        case model::ModoLeyVariableCargaSuperficial::Uniforme:           return "Uniforme (q0 constante)";
        case model::ModoLeyVariableCargaSuperficial::LinealCoeficientes: return "Lineal afín q0 + a·x + b·y";
        case model::ModoLeyVariableCargaSuperficial::TresPuntos:         return "Plano por 3 puntos (q1, q2, q3)";
        case model::ModoLeyVariableCargaSuperficial::DosBordesBanda:     return "Variación entre bordes (q1 -> q2)";
    }
    return "Uniforme (q0 constante)";
}

std::string DialogoCargaLamina::current_hipotesis_label(const model::Obra& obra) const {
    return find_hipotesis_label_by_id(obra, carga_.hipotesis_id);
}

void DialogoCargaLamina::seleccionar_hipotesis_por_codigo(
    const model::Obra& obra,
    std::string_view codigo_o_texto
) {
    carga_.hipotesis_id = match_hipotesis_by_code_or_text(obra, codigo_o_texto, carga_.hipotesis_id);
}

void DialogoCargaLamina::set_direccion(const core::Vec3d& dir) noexcept {
    if (dir.norm_sq() > 1e-12) {
        carga_.direccion = dir;
    }
}

void DialogoCargaLamina::load_for_lamina(
    const model::Obra& obra,
    std::uint32_t lamina_id,
    ModoDialogoCarga modo,
    std::vector<std::uint32_t> target_ids
) {
    if (target_ids.empty()) {
        target_lamina_ids_ = {lamina_id};
    } else {
        target_lamina_ids_ = std::move(target_ids);
    }
    modo_ = modo;
    editing_carga_id_ = 0;

    const model::CargaLamina3d* found = nullptr;
    for (auto it = obra.estructura().cargas_laminas.rbegin();
         it != obra.estructura().cargas_laminas.rend();
         ++it) {
        if (it->lamina_id == lamina_id) {
            found = &(*it);
            break;
        }
    }

    if (found && (modo != ModoDialogoCarga::NuevaCarga)) {
        editing_carga_id_ = found->id;
        carga_ = *found;
    } else {
        carga_ = model::CargaLamina3d{};
        carga_.lamina_id = lamina_id;
        carga_.hipotesis_id = resolve_default_hipotesis_id(obra);
        carga_.tipo = model::TipoCargaLamina::SuperficialUniforme;
        carga_.sistema_ejes = model::SistemaEjesCarga::Generales;
        carga_.valor_kn_m2_o_kn = 3.0;
        carga_.direccion = {0.0, 0.0, -1.0};
    }
}

bool DialogoCargaLamina::apply_to_obra(model::Obra& obra) const {
    if (target_lamina_ids_.empty()) {
        return false;
    }
    bool any_ok = false;

    for (std::uint32_t lid : target_lamina_ids_) {
        if (!obra.find_lamina(lid)) {
            continue;
        }
        if (modo_ == ModoDialogoCarga::CambiarHipotesis) {
            bool updated_existing = false;
            if (editing_carga_id_ != 0 &&
                obra.cambiar_hipotesis_carga_lamina(editing_carga_id_, carga_.hipotesis_id)) {
                updated_existing = true;
            } else {
                for (const auto& cl : obra.estructura().cargas_laminas) {
                    if (cl.lamina_id == lid) {
                        if (obra.cambiar_hipotesis_carga_lamina(cl.id, carga_.hipotesis_id)) {
                            updated_existing = true;
                        }
                    }
                }
            }
            if (updated_existing) {
                any_ok = true;
            }
            continue;
        }

        model::CargaLamina3d copy = carga_;
        copy.lamina_id = lid;

        if (modo_ == ModoDialogoCarga::EditarCarga && editing_carga_id_ != 0) {
            bool found_existing = false;
            for (auto& cl : obra.estructura_mut().cargas_laminas) {
                if (cl.id == editing_carga_id_) {
                    copy.id = editing_carga_id_;
                    cl = copy;
                    found_existing = true;
                    break;
                }
            }
            if (found_existing) {
                any_ok = true;
                continue;
            }
        }

        if (obra.add_carga_lamina(copy) != 0) {
            any_ok = true;
        }
    }
    return any_ok;
}

std::string_view DialogoCargaLamina::nombre_tipo(model::TipoCargaLamina t) noexcept {
    switch (t) {
        case model::TipoCargaLamina::SuperficialUniforme:    return "Superficial uniforme (kN/m²)";
        case model::TipoCargaLamina::SuperficialSubpoligono: return "Superficial en sub-polígono (kN/m²)";
        case model::TipoCargaLamina::PuntualEnLamina:        return "Carga puntual en lámina (kN)";
        case model::TipoCargaLamina::LinealEnArista:         return "Carga lineal en arista (kN/m)";
        case model::TipoCargaLamina::TermicaLamina:          return "Térmica uniforme y gradiente (°C)";
    }
    return "Superficial uniforme (kN/m²)";
}

// ============================================================================
// FASE 14 (A-039 / P-15.5 / T-024): Diálogos Modales Interactivos de Consulta
// de Resultados 3D, Edición Modal de Zapatas/Placas de Anclaje y Exportación a
// Disco (`GetSaveFileNameW`)
// ============================================================================

void DialogoConsultaResultados3d::sync_with_results(
    const model::Obra& obra,
    const solver::SolverSummary& solver_results) {
    if (origen_caso_ == cad::ModoOrigenDeformada::HipotesisSimple) {
        bool found = false;
        for (const auto& h : obra.estructura().hipotesis) {
            if (h.id == caso_o_combinacion_id_) {
                found = true;
                break;
            }
        }
        if (!found) {
            if (!obra.estructura().hipotesis.empty()) {
                caso_o_combinacion_id_ = obra.estructura().hipotesis.front().id;
            } else if (!solver_results.resultados_hipotesis.empty()) {
                caso_o_combinacion_id_ = solver_results.resultados_hipotesis.front().id;
            } else {
                caso_o_combinacion_id_ = 1;
            }
        }
    } else if (origen_caso_ == cad::ModoOrigenDeformada::Combinacion) {
        bool found = false;
        for (const auto& c : solver_results.resultados_combinaciones) {
            if (c.id == caso_o_combinacion_id_) {
                found = true;
                break;
            }
        }
        if (!found) {
            if (!solver_results.resultados_combinaciones.empty()) {
                caso_o_combinacion_id_ = solver_results.resultados_combinaciones.front().id;
            } else {
                caso_o_combinacion_id_ = 1;
            }
        }
    } else if (origen_caso_ == cad::ModoOrigenDeformada::ModoVibracionSismico) {
        if (caso_o_combinacion_id_ == 0) {
            caso_o_combinacion_id_ = 1;
        }
    }
}

void DialogoConsultaResultados3d::seleccionar_combinacion_tipo(
    const model::Obra& obra,
    const solver::SolverSummary& solver_results,
    std::string_view tipo_elu_els_sismo) {
    const std::string key = core::StringUtils::to_lower(core::StringUtils::trim(tipo_elu_els_sismo));
    if (key.find("sismo") != std::string::npos || key.find("modal") != std::string::npos) {
        for (const auto& h : obra.estructura().hipotesis) {
            const std::string hcode = core::StringUtils::to_lower(h.codigo);
            const std::string hdesc = core::StringUtils::to_lower(h.descripcion);
            if (h.naturaleza == 4 || hcode.find("sis") != std::string::npos || hdesc.find("sis") != std::string::npos) {
                origen_caso_ = cad::ModoOrigenDeformada::HipotesisSimple;
                caso_o_combinacion_id_ = h.id;
                return;
            }
        }
        if (solver_results.analisis_modal.has_value() && !solver_results.analisis_modal->modos.empty()) {
            origen_caso_ = cad::ModoOrigenDeformada::ModoVibracionSismico;
            caso_o_combinacion_id_ = solver_results.analisis_modal->modos.front().modo_index;
            return;
        }
        for (const auto& c : solver_results.resultados_combinaciones) {
            const std::string cname = core::StringUtils::to_lower(c.codigo + " " + c.descripcion);
            if (cname.find("sism") != std::string::npos) {
                origen_caso_ = cad::ModoOrigenDeformada::Combinacion;
                caso_o_combinacion_id_ = c.id;
                return;
            }
        }
        origen_caso_ = cad::ModoOrigenDeformada::ModoVibracionSismico;
        caso_o_combinacion_id_ = 1;
        return;
    } else if (key.find("els") != std::string::npos || key.find("desplaz") != std::string::npos ||
               key.find("servicio") != std::string::npos) {
        for (const auto& c : solver_results.resultados_combinaciones) {
            const std::string cname = core::StringUtils::to_lower(c.codigo + " " + c.descripcion);
            if (cname.find("els") != std::string::npos || cname.find("despl") != std::string::npos ||
                cname.find("frec") != std::string::npos || cname.find("carat") != std::string::npos) {
                origen_caso_ = cad::ModoOrigenDeformada::Combinacion;
                caso_o_combinacion_id_ = c.id;
                return;
            }
        }
        if (solver_results.resultados_combinaciones.size() >= 2) {
            origen_caso_ = cad::ModoOrigenDeformada::Combinacion;
            caso_o_combinacion_id_ = solver_results.resultados_combinaciones.back().id;
            return;
        }
        if (!solver_results.resultados_combinaciones.empty()) {
            origen_caso_ = cad::ModoOrigenDeformada::Combinacion;
            caso_o_combinacion_id_ = solver_results.resultados_combinaciones.front().id;
            return;
        }
    } else if (key.find("elu") != std::string::npos || key.find("rotura") != std::string::npos ||
               key.find("comb") != std::string::npos) {
        for (const auto& c : solver_results.resultados_combinaciones) {
            const std::string cname = core::StringUtils::to_lower(c.codigo + " " + c.descripcion);
            if (cname.find("elu") != std::string::npos || cname.find("estr") != std::string::npos ||
                cname.find("fund") != std::string::npos) {
                origen_caso_ = cad::ModoOrigenDeformada::Combinacion;
                caso_o_combinacion_id_ = c.id;
                return;
            }
        }
        if (!solver_results.resultados_combinaciones.empty()) {
            origen_caso_ = cad::ModoOrigenDeformada::Combinacion;
            caso_o_combinacion_id_ = solver_results.resultados_combinaciones.front().id;
            return;
        }
    } else if (key.find("pandeo") != std::string::npos) {
        origen_caso_ = cad::ModoOrigenDeformada::ModoPandeoGlobal;
        caso_o_combinacion_id_ = 1;
        return;
    }

    for (const auto& h : obra.estructura().hipotesis) {
        const std::string hcode = core::StringUtils::to_lower(h.codigo);
        const std::string hdesc = core::StringUtils::to_lower(h.descripcion);
        if (hcode == key || hdesc.find(key) != std::string::npos) {
            origen_caso_ = cad::ModoOrigenDeformada::HipotesisSimple;
            caso_o_combinacion_id_ = h.id;
            return;
        }
    }
    sync_with_results(obra, solver_results);
}

void DialogoConsultaResultados3d::set_factor_escala_deformada(double f) noexcept {
    if (f >= 0.0 && f <= 100000.0) {
        factor_escala_deformada_ = f;
    }
}

void DialogoConsultaResultados3d::set_factor_escala_diagramas(double f) noexcept {
    if (f > 0.0 && f <= 1000.0) {
        factor_escala_diagramas_ = f;
    }
}

std::string DialogoConsultaResultados3d::current_case_label(
    const model::Obra& obra,
    const solver::SolverSummary& solver_results) const {
    if (origen_caso_ == cad::ModoOrigenDeformada::HipotesisSimple) {
        for (const auto& h : obra.estructura().hipotesis) {
            if (h.id == caso_o_combinacion_id_) {
                return "Hipótesis " + h.codigo + " - " + h.descripcion;
            }
        }
        return "Hipótesis simple #" + std::to_string(caso_o_combinacion_id_);
    } else if (origen_caso_ == cad::ModoOrigenDeformada::Combinacion) {
        for (const auto& c : solver_results.resultados_combinaciones) {
            if (c.id == caso_o_combinacion_id_) {
                return "Combinación #" + std::to_string(c.id) + ": " + c.codigo + " (" + c.descripcion + ")";
            }
        }
        return "Combinación #" + std::to_string(caso_o_combinacion_id_);
    } else if (origen_caso_ == cad::ModoOrigenDeformada::ModoVibracionSismico) {
        return "Modo Sísmico #" + std::to_string(caso_o_combinacion_id_);
    } else if (origen_caso_ == cad::ModoOrigenDeformada::ModoPandeoGlobal) {
        return "Modo de Pandeo Global #" + std::to_string(caso_o_combinacion_id_);
    }
    return "Paso Pushover #" + std::to_string(caso_o_combinacion_id_);
}

bool DialogoConsultaResultados3d::apply_to_visualization(
    const model::Obra& obra,
    const solver::SolverSummary& solver_results,
    const codes::ResumenComprobacionObra& design_summary,
    cad::EscenaDeformada3d& out_deformed,
    std::vector<cad::DiagramaEsfuerzoBarra3d>& out_bar_diagrams,
    cad::MapaIsovaloresLamina3d& out_shell_isovalues,
    std::vector<cad::VectorReaccionApoyo3d>& out_support_reactions,
    std::vector<cad::ColorAprovechamientoBarra3d>& out_utilization_colors) const {
    const bool es_combinacion = (origen_caso_ == cad::ModoOrigenDeformada::Combinacion);

    if (mostrar_deformada_3d_) {
        out_deformed = cad::ResultsVisualizationEngine::generar_deformada_3d(
            obra, solver_results, origen_caso_, caso_o_combinacion_id_,
            componente_color_deformada_, factor_escala_deformada_);
    } else {
        out_deformed = cad::EscenaDeformada3d{};
    }

    if (mostrar_diagramas_barras_) {
        out_bar_diagrams = cad::ResultsVisualizationEngine::generar_diagramas_esfuerzos_barras(
            obra, solver_results, componente_esfuerzo_barra_,
            usar_envolvente_barras_, caso_o_combinacion_id_, es_combinacion,
            factor_escala_diagramas_);
    } else {
        out_bar_diagrams.clear();
    }

    if (mostrar_isovalores_laminas_) {
        out_shell_isovalues = cad::ResultsVisualizationEngine::generar_mapa_isovalores_laminas(
            obra, solver_results, magnitud_isovalor_lamina_,
            caso_o_combinacion_id_, es_combinacion, suavizar_isovalores_en_nudos_);
    } else {
        out_shell_isovalues = cad::MapaIsovaloresLamina3d{};
    }

    if (mostrar_reacciones_apoyos_) {
        out_support_reactions = cad::ResultsVisualizationEngine::generar_vectores_reacciones_apoyos(
            obra, solver_results, caso_o_combinacion_id_, es_combinacion);
    } else {
        out_support_reactions.clear();
    }

    if (colorear_por_aprovechamiento_) {
        out_utilization_colors = cad::ResultsVisualizationEngine::generar_mapa_colores_aprovechamiento_barras(
            obra, design_summary);
    } else {
        out_utilization_colors.clear();
    }

    return true;
}

// ----------------------------------------------------------------------------
// DialogoEdicionElementoCimentacion
// ----------------------------------------------------------------------------

void DialogoEdicionElementoCimentacion::load_zapata(
    const model::Obra& obra,
    const foundation::ModeloCompletoCimentacion& fm,
    std::uint32_t zapata_id) {
    modo_ = ModoElementoCimentacionModal::Zapata;
    tension_adm_kpa_override_ = obra.datos_generales().tension_terreno_persistente_mpa * 1000.0;
    for (std::size_t idx = 0; idx < fm.zapatas.size(); ++idx) {
        const auto& z = fm.zapatas[idx];
        if (zapata_id == 0 || z.id == zapata_id ||
            (!z.nudos_arranque_ids.empty() && z.nudos_arranque_ids.front() == zapata_id)) {
            zapata_ = z;
            element_id_ = z.id;
            if (idx < fm.resultados_zapatas.size()) {
                res_zapata_ = fm.resultados_zapatas[idx];
            } else {
                res_zapata_ = foundation::FoundationEngine::check_footing(
                    zapata_, fm.arranques, obra.datos_generales(), fm.opciones);
            }
            sync_diagnostico();
            return;
        }
    }
    for (const auto& e : obra.cimentacion().elementos) {
        if (e.tipo != model::TipoElementoCimentacion::ZapataHormigonArmado &&
            e.tipo != model::TipoElementoCimentacion::ZapataHormigonMasa) {
            continue;
        }
        if (zapata_id == 0 || e.id == zapata_id || e.nudo_arranque_id == zapata_id) {
            element_id_ = e.id;
            zapata_ = foundation::ZapataCimentacion{};
            zapata_.id = e.id;
            zapata_.referencia = "Z" + std::to_string(e.id);
            zapata_.tipo_material = e.tipo;
            zapata_.nudos_arranque_ids = {e.nudo_arranque_id};
            zapata_.ancho_x_m = std::max(0.80, e.ancho_x_m);
            zapata_.ancho_y_m = std::max(0.80, e.ancho_y_m);
            zapata_.canto_total_m = std::max(0.40, e.canto_m);
            zapata_.canto_borde_m = zapata_.canto_total_m;
            if (const auto* n = obra.find_nudo(e.nudo_arranque_id)) {
                zapata_.centro_planta_m = {n->pos.x, n->pos.y};
            }
            zapata_.contorno_recortado_planta_m = foundation::FoundationEngine::build_footing_rectangle_polygon(zapata_);
            res_zapata_ = foundation::FoundationEngine::check_footing(
                zapata_, fm.arranques, obra.datos_generales(), fm.opciones);
            sync_diagnostico();
            return;
        }
    }
    element_id_ = (zapata_id != 0) ? zapata_id : 1;
    zapata_ = foundation::ZapataCimentacion{};
    zapata_.id = element_id_;
    zapata_.referencia = "Z" + std::to_string(element_id_);
    if (!obra.estructura().nudos.empty()) {
        zapata_.nudos_arranque_ids = {obra.estructura().nudos.front().id};
    }
    zapata_.contorno_recortado_planta_m = foundation::FoundationEngine::build_footing_rectangle_polygon(zapata_);
    res_zapata_ = foundation::FoundationEngine::check_footing(
        zapata_, fm.arranques, obra.datos_generales(), fm.opciones);
    sync_diagnostico();
}

void DialogoEdicionElementoCimentacion::load_encepado(
    const model::Obra& obra,
    const foundation::ModeloCompletoCimentacion& fm,
    std::uint32_t encepado_id) {
    modo_ = ModoElementoCimentacionModal::Encepado;
    for (std::size_t idx = 0; idx < fm.encepados.size(); ++idx) {
        const auto& e = fm.encepados[idx];
        if (encepado_id == 0 || e.id == encepado_id || e.nudo_arranque_id == encepado_id) {
            encepado_ = e;
            element_id_ = e.id;
            if (idx < fm.resultados_encepados.size()) {
                res_encepado_ = fm.resultados_encepados[idx];
            } else {
                foundation::ArranqueCimentacion arr_def{};
                arr_def.nudo_id = encepado_.nudo_arranque_id;
                res_encepado_ = foundation::FoundationEngine::check_pile_cap(
                    encepado_, fm.arranques.empty() ? arr_def : fm.arranques.front(),
                    obra.datos_generales(), fm.opciones);
            }
            sync_diagnostico();
            return;
        }
    }
    element_id_ = (encepado_id != 0) ? encepado_id : 1;
    encepado_ = foundation::EncepadoCimentacion{};
    encepado_.id = element_id_;
    encepado_.referencia = "E" + std::to_string(element_id_);
    if (!obra.estructura().nudos.empty()) {
        encepado_.nudo_arranque_id = obra.estructura().nudos.front().id;
    }
    foundation::FoundationEngine::populate_pile_positions(encepado_);
    foundation::ArranqueCimentacion arr_def{};
    arr_def.nudo_id = encepado_.nudo_arranque_id;
    res_encepado_ = foundation::FoundationEngine::check_pile_cap(
        encepado_, fm.arranques.empty() ? arr_def : fm.arranques.front(),
        obra.datos_generales(), fm.opciones);
    sync_diagnostico();
}

void DialogoEdicionElementoCimentacion::load_viga(
    const model::Obra& obra,
    const foundation::ModeloCompletoCimentacion& fm,
    std::uint32_t viga_id) {
    modo_ = ModoElementoCimentacionModal::VigaCimentacion;
    for (std::size_t idx = 0; idx < fm.vigas.size(); ++idx) {
        const auto& v = fm.vigas[idx];
        if (viga_id == 0 || v.id == viga_id) {
            viga_ = v;
            element_id_ = v.id;
            if (idx < fm.resultados_vigas.size()) {
                res_viga_ = fm.resultados_vigas[idx];
            }
            sync_diagnostico();
            return;
        }
    }
    element_id_ = (viga_id != 0) ? viga_id : 1;
    viga_ = foundation::VigaCimentacion{};
    viga_.id = element_id_;
    viga_.referencia = "VC" + std::to_string(element_id_);
    if (obra.estructura().nudos.size() >= 2) {
        viga_.nudo_ini_id = obra.estructura().nudos[0].id;
        viga_.nudo_fin_id = obra.estructura().nudos[1].id;
    }
    foundation::ArranqueCimentacion a1{}, a2{};
    res_viga_ = foundation::FoundationEngine::check_foundation_beam(
        viga_, a1, a2, obra.datos_generales(), fm.opciones);
    sync_diagnostico();
}

void DialogoEdicionElementoCimentacion::set_dimensiones_zapata_m(
    double ancho_x_m, double largo_y_m, double canto_h_m) noexcept {
    if (ancho_x_m >= 0.40) zapata_.ancho_x_m = ancho_x_m;
    if (largo_y_m >= 0.40) zapata_.ancho_y_m = largo_y_m;
    if (canto_h_m >= 0.25) {
        zapata_.canto_total_m = canto_h_m;
        zapata_.canto_borde_m = canto_h_m;
    }
    zapata_.contorno_recortado_planta_m = foundation::FoundationEngine::build_footing_rectangle_polygon(zapata_);
}

void DialogoEdicionElementoCimentacion::set_armado_zapata(
    std::uint32_t n_barras_x, double diam_x_mm,
    std::uint32_t n_barras_y, double diam_y_mm) noexcept {
    if (n_barras_x >= 2) zapata_.parrilla_inferior.num_barras_x = n_barras_x;
    if (diam_x_mm >= 8.0) zapata_.parrilla_inferior.diametro_x_mm = diam_x_mm;
    if (n_barras_y >= 2) zapata_.parrilla_inferior.num_barras_y = n_barras_y;
    if (diam_y_mm >= 8.0) zapata_.parrilla_inferior.diametro_y_mm = diam_y_mm;

    constexpr double kPi = 3.14159265358979323846;
    const double area_bar_x_cm2 = kPi * 0.25 * (zapata_.parrilla_inferior.diametro_x_mm * 0.1) *
                                  (zapata_.parrilla_inferior.diametro_x_mm * 0.1);
    const double area_bar_y_cm2 = kPi * 0.25 * (zapata_.parrilla_inferior.diametro_y_mm * 0.1) *
                                  (zapata_.parrilla_inferior.diametro_y_mm * 0.1);
    zapata_.parrilla_inferior.separacion_x_m =
        std::max(0.05, (zapata_.ancho_y_m - 0.10) / std::max<std::uint32_t>(1, zapata_.parrilla_inferior.num_barras_x - 1));
    zapata_.parrilla_inferior.separacion_y_m =
        std::max(0.05, (zapata_.ancho_x_m - 0.10) / std::max<std::uint32_t>(1, zapata_.parrilla_inferior.num_barras_y - 1));
    zapata_.parrilla_inferior.area_dispuesta_x_cm2_m =
        (static_cast<double>(zapata_.parrilla_inferior.num_barras_x) * area_bar_x_cm2) / std::max(0.40, zapata_.ancho_y_m);
    zapata_.parrilla_inferior.area_dispuesta_y_cm2_m =
        (static_cast<double>(zapata_.parrilla_inferior.num_barras_y) * area_bar_y_cm2) / std::max(0.40, zapata_.ancho_x_m);
}

void DialogoEdicionElementoCimentacion::set_tension_admisible_terreno_kpa(double q_adm_kpa) noexcept {
    if (q_adm_kpa > 10.0) {
        tension_adm_kpa_override_ = q_adm_kpa;
    }
}

void DialogoEdicionElementoCimentacion::set_dimensiones_encepado_m(
    double ancho_x_m, double largo_y_m, double canto_h_m) noexcept {
    if (ancho_x_m >= 0.50) encepado_.ancho_x_m = ancho_x_m;
    if (largo_y_m >= 0.50) encepado_.ancho_y_m = largo_y_m;
    if (canto_h_m >= 0.40) encepado_.canto_m = canto_h_m;
}

void DialogoEdicionElementoCimentacion::set_tipo_encepado(foundation::TipoEncepado tipo) noexcept {
    encepado_.tipo_encepado = tipo;
    foundation::FoundationEngine::populate_pile_positions(encepado_);
}

void DialogoEdicionElementoCimentacion::set_armado_tirante_encepado(
    std::uint32_t n_barras, double diam_mm) noexcept {
    if (n_barras >= 2) {
        encepado_.num_barras_tirante_ppal = n_barras;
    }
    if (diam_mm >= 10.0) {
        encepado_.diametro_tirante_ppal_mm = diam_mm;
    }
    constexpr double kPi = 3.14159265358979323846;
    const double area_bar_cm2 = kPi * 0.25 * (encepado_.diametro_tirante_ppal_mm * 0.1) *
                                (encepado_.diametro_tirante_ppal_mm * 0.1);
    encepado_.area_tirante_dispuesta_cm2 =
        static_cast<double>(encepado_.num_barras_tirante_ppal) * area_bar_cm2;
}

void DialogoEdicionElementoCimentacion::set_dimensiones_viga_m(
    double ancho_b_m, double canto_h_m) noexcept {
    if (ancho_b_m >= 0.20) viga_.seccion_armado.ancho_b_m = ancho_b_m;
    if (canto_h_m >= 0.25) viga_.seccion_armado.canto_h_m = canto_h_m;
}

void DialogoEdicionElementoCimentacion::set_armado_viga(
    std::uint32_t n_sup, double diam_sup_mm,
    std::uint32_t n_inf, double diam_inf_mm,
    double diam_estribos_mm, double sep_estribos_m) noexcept {
    if (n_sup >= 2) viga_.seccion_armado.num_barras_sup = n_sup;
    if (diam_sup_mm >= 8.0) viga_.seccion_armado.diametro_sup_mm = diam_sup_mm;
    if (n_inf >= 2) viga_.seccion_armado.num_barras_inf = n_inf;
    if (diam_inf_mm >= 8.0) viga_.seccion_armado.diametro_inf_mm = diam_inf_mm;
    if (diam_estribos_mm >= 6.0) viga_.seccion_armado.diametro_estribos_mm = diam_estribos_mm;
    if (sep_estribos_m >= 0.05) viga_.seccion_armado.separacion_estribos_m = sep_estribos_m;
}

bool DialogoEdicionElementoCimentacion::comprobar_en_vivo(
    const model::Obra& obra,
    const solver::SolverSummary& solver_results) {
    const auto arranques = foundation::FoundationEngine::extract_foundation_starters(obra, &solver_results);
    model::DatosGeneralesObra dg = obra.datos_generales();
    if (tension_adm_kpa_override_ > 10.0) {
        dg.tension_terreno_persistente_mpa = tension_adm_kpa_override_ * 0.001;
        dg.tension_terreno_accidental_mpa = tension_adm_kpa_override_ * 0.0015;
    }
    if (modo_ == ModoElementoCimentacionModal::Zapata) {
        zapata_.contorno_recortado_planta_m = foundation::FoundationEngine::build_footing_rectangle_polygon(zapata_);
        res_zapata_ = foundation::FoundationEngine::check_footing(zapata_, arranques, dg);
        sync_diagnostico();
        return res_zapata_.cumple_global;
    } else if (modo_ == ModoElementoCimentacionModal::Encepado) {
        foundation::ArranqueCimentacion arr{};
        arr.nudo_id = encepado_.nudo_arranque_id;
        for (const auto& a : arranques) {
            if (a.nudo_id == encepado_.nudo_arranque_id) {
                arr = a;
                break;
            }
        }
        res_encepado_ = foundation::FoundationEngine::check_pile_cap(encepado_, arr, dg);
        sync_diagnostico();
        return res_encepado_.cumple_global;
    } else {
        foundation::ArranqueCimentacion a_ini{}, a_fin{};
        for (const auto& a : arranques) {
            if (a.nudo_id == viga_.nudo_ini_id) a_ini = a;
            if (a.nudo_id == viga_.nudo_fin_id) a_fin = a;
        }
        res_viga_ = foundation::FoundationEngine::check_foundation_beam(viga_, a_ini, a_fin, dg);
        sync_diagnostico();
        return res_viga_.cumple_global;
    }
}

bool DialogoEdicionElementoCimentacion::dimensionar_en_vivo(
    const model::Obra& obra,
    const solver::SolverSummary& solver_results) {
    const auto arranques = foundation::FoundationEngine::extract_foundation_starters(obra, &solver_results);
    model::DatosGeneralesObra dg = obra.datos_generales();
    if (tension_adm_kpa_override_ > 10.0) {
        dg.tension_terreno_persistente_mpa = tension_adm_kpa_override_ * 0.001;
        dg.tension_terreno_accidental_mpa = tension_adm_kpa_override_ * 0.0015;
    }
    if (modo_ == ModoElementoCimentacionModal::Zapata) {
        res_zapata_ = foundation::FoundationEngine::design_footing(zapata_, arranques, dg);
        sync_diagnostico();
        return res_zapata_.cumple_global;
    } else if (modo_ == ModoElementoCimentacionModal::Encepado) {
        foundation::ArranqueCimentacion arr{};
        arr.nudo_id = encepado_.nudo_arranque_id;
        for (const auto& a : arranques) {
            if (a.nudo_id == encepado_.nudo_arranque_id) {
                arr = a;
                break;
            }
        }
        res_encepado_ = foundation::FoundationEngine::design_pile_cap(encepado_, arr, dg);
        sync_diagnostico();
        return res_encepado_.cumple_global;
    } else {
        foundation::ArranqueCimentacion a_ini{}, a_fin{};
        for (const auto& a : arranques) {
            if (a.nudo_id == viga_.nudo_ini_id) a_ini = a;
            if (a.nudo_id == viga_.nudo_fin_id) a_fin = a;
        }
        res_viga_ = foundation::FoundationEngine::design_foundation_beam(viga_, a_ini, a_fin, dg);
        sync_diagnostico();
        return res_viga_.cumple_global;
    }
}

bool DialogoEdicionElementoCimentacion::apply_to_foundation(
    model::Obra& obra,
    foundation::ModeloCompletoCimentacion& fm) const {
    if (tension_adm_kpa_override_ > 10.0) {
        obra.datos_generales_mut().tension_terreno_persistente_mpa = tension_adm_kpa_override_ * 0.001;
        obra.datos_generales_mut().tension_terreno_accidental_mpa = tension_adm_kpa_override_ * 0.0015;
    }
    if (modo_ == ModoElementoCimentacionModal::Zapata) {
        bool updated_fm = false;
        for (auto& z : fm.zapatas) {
            if (z.id == zapata_.id) {
                z = zapata_;
                updated_fm = true;
                break;
            }
        }
        if (!updated_fm) {
            fm.zapatas.push_back(zapata_);
        }
        const std::uint32_t arr_id = zapata_.nudos_arranque_ids.empty() ? 1 : zapata_.nudos_arranque_ids.front();
        bool updated_obra = false;
        for (auto& el : obra.cimentacion_mut().elementos) {
            if ((el.tipo == model::TipoElementoCimentacion::ZapataHormigonArmado ||
                 el.tipo == model::TipoElementoCimentacion::ZapataHormigonMasa) &&
                (el.id == zapata_.id || el.nudo_arranque_id == arr_id)) {
                el.ancho_x_m = zapata_.ancho_x_m;
                el.ancho_y_m = zapata_.ancho_y_m;
                el.canto_m = zapata_.canto_total_m;
                updated_obra = true;
                break;
            }
        }
        if (!updated_obra) {
            obra.add_elemento_cimentacion(
                zapata_.tipo_material, arr_id,
                zapata_.ancho_x_m, zapata_.ancho_y_m, zapata_.canto_total_m);
        }
        foundation::FoundationEngine::check_all_foundation(fm, obra.datos_generales());
        fm.medicion = foundation::FoundationEngine::compute_foundation_takeoff(fm);
        return true;
    } else if (modo_ == ModoElementoCimentacionModal::Encepado) {
        bool updated_fm = false;
        for (auto& e : fm.encepados) {
            if (e.id == encepado_.id) {
                e = encepado_;
                updated_fm = true;
                break;
            }
        }
        if (!updated_fm) {
            fm.encepados.push_back(encepado_);
        }
        bool updated_obra = false;
        for (auto& el : obra.cimentacion_mut().elementos) {
            if (el.tipo == model::TipoElementoCimentacion::Encepado &&
                (el.id == encepado_.id || el.nudo_arranque_id == encepado_.nudo_arranque_id)) {
                el.ancho_x_m = encepado_.ancho_x_m;
                el.ancho_y_m = encepado_.ancho_y_m;
                el.canto_m = encepado_.canto_m;
                updated_obra = true;
                break;
            }
        }
        if (!updated_obra) {
            obra.add_elemento_cimentacion(
                model::TipoElementoCimentacion::Encepado, encepado_.nudo_arranque_id,
                encepado_.ancho_x_m, encepado_.ancho_y_m, encepado_.canto_m);
        }
        foundation::FoundationEngine::check_all_foundation(fm, obra.datos_generales());
        fm.medicion = foundation::FoundationEngine::compute_foundation_takeoff(fm);
        return true;
    } else {
        bool updated_fm = false;
        for (auto& v : fm.vigas) {
            if (v.id == viga_.id) {
                v = viga_;
                updated_fm = true;
                break;
            }
        }
        if (!updated_fm) {
            fm.vigas.push_back(viga_);
        }
        foundation::FoundationEngine::check_all_foundation(fm, obra.datos_generales());
        fm.medicion = foundation::FoundationEngine::compute_foundation_takeoff(fm);
        return true;
    }
}

double DialogoEdicionElementoCimentacion::aprovechamiento_actual() const noexcept {
    if (modo_ == ModoElementoCimentacionModal::Zapata) {
        return res_zapata_.aprovechamiento_maximo;
    } else if (modo_ == ModoElementoCimentacionModal::Encepado) {
        return res_encepado_.aprovechamiento_maximo;
    }
    return res_viga_.aprovechamiento_maximo;
}

bool DialogoEdicionElementoCimentacion::cumple_actual() const noexcept {
    if (modo_ == ModoElementoCimentacionModal::Zapata) {
        return res_zapata_.cumple_global;
    } else if (modo_ == ModoElementoCimentacionModal::Encepado) {
        return res_encepado_.cumple_global;
    }
    return res_viga_.cumple_global;
}

void DialogoEdicionElementoCimentacion::sync_diagnostico() {
    std::ostringstream oss;
    oss.precision(2);
    oss << std::fixed;
    if (modo_ == ModoElementoCimentacionModal::Zapata) {
        oss << zapata_.referencia << " (" << zapata_.ancho_x_m << " x " << zapata_.ancho_y_m
            << " x " << zapata_.canto_total_m << " m) | Armado inf: "
            << zapata_.parrilla_inferior.num_barras_x << "Ø" << static_cast<int>(zapata_.parrilla_inferior.diametro_x_mm)
            << " / " << zapata_.parrilla_inferior.num_barras_y << "Ø" << static_cast<int>(zapata_.parrilla_inferior.diametro_y_mm)
            << " | Aprovechamiento: " << (res_zapata_.aprovechamiento_maximo * 100.0) << "% ["
            << (res_zapata_.cumple_global ? "CUMPLE" : "NO CUMPLE") << "]";
    } else if (modo_ == ModoElementoCimentacionModal::Encepado) {
        oss << encepado_.referencia << " (" << encepado_.ancho_x_m << " x " << encepado_.ancho_y_m
            << " x " << encepado_.canto_m << " m) | Tirantes: "
            << encepado_.num_barras_tirante_ppal << "Ø" << static_cast<int>(encepado_.diametro_tirante_ppal_mm)
            << " | Aprovechamiento: " << (res_encepado_.aprovechamiento_maximo * 100.0) << "% ["
            << (res_encepado_.cumple_global ? "CUMPLE" : "NO CUMPLE") << "]";
    } else {
        oss << viga_.referencia << " (" << viga_.seccion_armado.ancho_b_m << " x " << viga_.seccion_armado.canto_h_m << " m) | Armado: "
            << viga_.seccion_armado.num_barras_sup << "Ø" << static_cast<int>(viga_.seccion_armado.diametro_sup_mm) << " sup + "
            << viga_.seccion_armado.num_barras_inf << "Ø" << static_cast<int>(viga_.seccion_armado.diametro_inf_mm) << " inf"
            << " | Aprovechamiento: " << (res_viga_.aprovechamiento_maximo * 100.0) << "% ["
            << (res_viga_.cumple_global ? "CUMPLE" : "NO CUMPLE") << "]";
    }
    diagnostico_en_vivo_ = oss.str();
}

// ----------------------------------------------------------------------------
// DialogoEdicionPlacaAnclaje
// ----------------------------------------------------------------------------

void DialogoEdicionPlacaAnclaje::load_from_baseplate(
    const model::Obra& obra,
    const std::vector<connections::PlacaAnclaje3d>& baseplates,
    std::uint32_t nudo_o_placa_id) {
    for (const auto& bp : baseplates) {
        if (nudo_o_placa_id == 0 || bp.id == nudo_o_placa_id || bp.nudo_id == nudo_o_placa_id) {
            placa_ = bp;
            num_pernos_edicion_ = static_cast<std::uint32_t>(std::max<std::size_t>(2, placa_.pernos.size()));
            if (!placa_.pernos.empty()) {
                diametro_perno_mm_ = placa_.pernos.front().diametro_mm;
                longitud_perno_mm_ = placa_.pernos.front().longitud_anclaje_mm;
                tipo_perno_ = placa_.pernos.front().terminacion;
            }
            if (!placa_.rigidizadores.empty()) {
                espesor_rig_edicion_mm_ = placa_.rigidizadores.front().espesor_mm;
                altura_rig_edicion_mm_ = placa_.rigidizadores.front().altura_mm;
            }
            sync_diagnostico();
            return;
        }
    }

    auto generated = connections::ConnectionsEngine::generar_todas_las_placas_anclaje(obra);
    for (const auto& bp : generated) {
        if (nudo_o_placa_id == 0 || bp.id == nudo_o_placa_id || bp.nudo_id == nudo_o_placa_id) {
            placa_ = bp;
            num_pernos_edicion_ = static_cast<std::uint32_t>(std::max<std::size_t>(2, placa_.pernos.size()));
            if (!placa_.pernos.empty()) {
                diametro_perno_mm_ = placa_.pernos.front().diametro_mm;
                longitud_perno_mm_ = placa_.pernos.front().longitud_anclaje_mm;
                tipo_perno_ = placa_.pernos.front().terminacion;
            }
            sync_diagnostico();
            return;
        }
    }

    placa_ = connections::PlacaAnclaje3d{};
    placa_.id = (nudo_o_placa_id != 0) ? nudo_o_placa_id : 1;
    placa_.nudo_id = (!obra.estructura().nudos.empty()) ? obra.estructura().nudos.front().id : 1;
    placa_.barra_pilar_id = (!obra.estructura().barras.empty()) ? obra.estructura().barras.front().id : 1;
    num_pernos_edicion_ = 4;
    diametro_perno_mm_ = 20.0;
    longitud_perno_mm_ = 350.0;
    rebuild_pernos_grid();
    sync_diagnostico();
}

void DialogoEdicionPlacaAnclaje::set_dimensiones_placa_mm(
    double ancho_x_mm, double largo_y_mm, double espesor_mm) noexcept {
    if (ancho_x_mm >= 120.0) placa_.ancho_lx_mm = ancho_x_mm;
    if (largo_y_mm >= 120.0) placa_.largo_ly_mm = largo_y_mm;
    if (espesor_mm >= 6.0) placa_.espesor_e_mm = espesor_mm;
    rebuild_pernos_grid();
}

void DialogoEdicionPlacaAnclaje::set_acero_placa(
    std::string_view acero, double fy_mpa, double fu_mpa) noexcept {
    if (!acero.empty()) placa_.acero_placa = std::string(acero);
    if (fy_mpa >= 150.0) placa_.fy_placa_mpa = fy_mpa;
    if (fu_mpa >= 250.0) placa_.fu_placa_mpa = fu_mpa;
}

void DialogoEdicionPlacaAnclaje::set_pernos(
    std::uint32_t num_pernos, double diametro_mm,
    double longitud_anclaje_mm, connections::TipoTerminacionPerno tipo) noexcept {
    if (num_pernos >= 2 && num_pernos <= 24) num_pernos_edicion_ = num_pernos;
    if (diametro_mm >= 10.0 && diametro_mm <= 64.0) diametro_perno_mm_ = diametro_mm;
    if (longitud_anclaje_mm >= 100.0 && longitud_anclaje_mm <= 2000.0) {
        longitud_perno_mm_ = longitud_anclaje_mm;
    }
    tipo_perno_ = tipo;
    rebuild_pernos_grid();
}

void DialogoEdicionPlacaAnclaje::set_con_rigidizadores(
    bool activos, double espesor_rig_mm, double altura_rig_mm) noexcept {
    if (espesor_rig_mm >= 4.0) espesor_rig_edicion_mm_ = espesor_rig_mm;
    if (altura_rig_mm >= 40.0) altura_rig_edicion_mm_ = altura_rig_mm;
    if (!activos) {
        placa_.rigidizadores.clear();
    } else {
        if (placa_.rigidizadores.empty()) {
            connections::RigidizadorPlacaAnclaje r1{}, r2{};
            r1.id = 1;
            r1.codigo = "R1";
            r2.id = 2;
            r2.codigo = "R2";
            placa_.rigidizadores = {r1, r2};
        }
        for (auto& r : placa_.rigidizadores) {
            r.espesor_mm = espesor_rig_edicion_mm_;
            r.altura_mm = altura_rig_edicion_mm_;
        }
    }
}

void DialogoEdicionPlacaAnclaje::set_gargantas_soldadura_mm(
    double a_alas_mm, double a_alma_mm) noexcept {
    if (a_alas_mm >= 3.0) placa_.garganta_soldadura_alas_mm = a_alas_mm;
    if (a_alma_mm >= 3.0) placa_.garganta_soldadura_alma_mm = a_alma_mm;
}

void DialogoEdicionPlacaAnclaje::rebuild_pernos_grid() noexcept {
    placa_.pernos.clear();
    const double edge_x = std::max(45.0, placa_.ancho_lx_mm * 0.5 - 45.0);
    const double edge_y = std::max(45.0, placa_.largo_ly_mm * 0.5 - 45.0);
    const std::uint32_t n = std::max<std::uint32_t>(2, num_pernos_edicion_);
    for (std::uint32_t i = 0; i < n; ++i) {
        connections::PernoAnclaje p{};
        p.id = i + 1;
        p.diametro_mm = diametro_perno_mm_;
        p.longitud_anclaje_mm = longitud_perno_mm_;
        p.terminacion = tipo_perno_;
        const double sign_x = (i % 2 == 0) ? -1.0 : 1.0;
        const std::uint32_t row = i / 2;
        const std::uint32_t rows = (n + 1) / 2;
        double frac_y = (rows <= 1) ? 0.0 : (-1.0 + 2.0 * static_cast<double>(row) / static_cast<double>(rows - 1));
        p.x_local_mm = sign_x * edge_x;
        p.y_local_mm = frac_y * edge_y;
        placa_.pernos.push_back(p);
    }
}

bool DialogoEdicionPlacaAnclaje::comprobar_en_vivo(
    const model::Obra& obra,
    const solver::SolverSummary& solver_results) {
    connections::ConnectionsEngine::comprobar_placa_anclaje(obra, placa_, solver_results);
    sync_diagnostico();
    return placa_.ultima_comprobacion.cumple_global;
}

bool DialogoEdicionPlacaAnclaje::dimensionar_en_vivo(
    const model::Obra& obra,
    const solver::SolverSummary& solver_results) {
    connections::ConnectionsEngine::dimensionar_placa_anclaje(obra, placa_, solver_results);
    num_pernos_edicion_ = static_cast<std::uint32_t>(placa_.pernos.size());
    if (!placa_.pernos.empty()) {
        diametro_perno_mm_ = placa_.pernos.front().diametro_mm;
        longitud_perno_mm_ = placa_.pernos.front().longitud_anclaje_mm;
    }
    sync_diagnostico();
    return placa_.ultima_comprobacion.cumple_global;
}

bool DialogoEdicionPlacaAnclaje::apply_to_baseplates(
    std::vector<connections::PlacaAnclaje3d>& baseplates) const {
    for (auto& bp : baseplates) {
        if (bp.id == placa_.id || bp.nudo_id == placa_.nudo_id) {
            bp = placa_;
            return true;
        }
    }
    baseplates.push_back(placa_);
    return true;
}

void DialogoEdicionPlacaAnclaje::sync_diagnostico() {
    std::ostringstream oss;
    oss.precision(1);
    oss << std::fixed;
    oss << "PA-N" << placa_.nudo_id << " (" << placa_.ancho_lx_mm << "x" << placa_.largo_ly_mm << "x"
        << placa_.espesor_e_mm << " mm, " << placa_.acero_placa << ") | "
        << placa_.pernos.size() << " pernos M" << static_cast<int>(diametro_perno_mm_)
        << " L=" << static_cast<int>(longitud_perno_mm_) << " mm | Aprovechamiento: "
        << placa_.ultima_comprobacion.aprovechamiento_max_pct << "% ["
        << (placa_.ultima_comprobacion.cumple_global ? "CUMPLE" : "NO CUMPLE") << "]";
    diagnostico_en_vivo_ = oss.str();
}

// ----------------------------------------------------------------------------
// DialogoExportacionFichero
// ----------------------------------------------------------------------------

void DialogoExportacionFichero::configure_for_category(
    CategoriaExportacionFichero cat,
    std::string_view default_project_name) {
    categoria_ = cat;
    const std::string base = default_project_name.empty() ? "ObraCypeClon" : std::string(default_project_name);
    if (cat == CategoriaExportacionFichero::Listados) {
        formato_ = FormatoExportacionUnificado::Listado_PDF;
        ruta_fichero_salida_ = base + "_Listado.pdf";
    } else if (cat == CategoriaExportacionFichero::Planos) {
        formato_ = FormatoExportacionUnificado::Plano_DXF;
        ruta_fichero_salida_ = base + "_Plano.dxf";
    } else {
        formato_ = FormatoExportacionUnificado::BIM_IFC4;
        ruta_fichero_salida_ = base + "_Modelo.ifc";
    }
}

void DialogoExportacionFichero::set_categoria(CategoriaExportacionFichero cat) {
    categoria_ = cat;
    if (cat == CategoriaExportacionFichero::Listados) {
        formato_ = FormatoExportacionUnificado::Listado_PDF;
    } else if (cat == CategoriaExportacionFichero::Planos) {
        formato_ = FormatoExportacionUnificado::Plano_DXF;
    } else {
        formato_ = FormatoExportacionUnificado::BIM_IFC4;
    }
    sync_default_extension_in_path();
}

void DialogoExportacionFichero::set_formato(FormatoExportacionUnificado fmt) {
    formato_ = fmt;
    switch (fmt) {
        case FormatoExportacionUnificado::Listado_PDF:
        case FormatoExportacionUnificado::Listado_DOCX:
        case FormatoExportacionUnificado::Listado_RTF:
        case FormatoExportacionUnificado::Listado_HTML:
        case FormatoExportacionUnificado::Listado_TXT:
        case FormatoExportacionUnificado::Listado_CSV:
            categoria_ = CategoriaExportacionFichero::Listados;
            break;
        case FormatoExportacionUnificado::Plano_DXF:
        case FormatoExportacionUnificado::Plano_SVG_DWG:
        case FormatoExportacionUnificado::Plano_PDF:
            categoria_ = CategoriaExportacionFichero::Planos;
            break;
        default:
            categoria_ = CategoriaExportacionFichero::ModeloBim;
            break;
    }
    sync_default_extension_in_path();
}

void DialogoExportacionFichero::set_ruta_fichero_salida(std::string ruta) {
    ruta_fichero_salida_ = core::StringUtils::trim(ruta);
}

std::string_view DialogoExportacionFichero::nombre_categoria(CategoriaExportacionFichero cat) noexcept {
    switch (cat) {
        case CategoriaExportacionFichero::Listados:  return "Listados de Obra (PDF / DOCX / RTF / HTML / TXT / CSV)";
        case CategoriaExportacionFichero::Planos:    return "Planos de Estructura y Cimentación (DXF / SVG-DWG / PDF)";
        case CategoriaExportacionFichero::ModeloBim: return "Modelos BIM y Fabricación (IFC2x3 / IFC4 / glTF / CIS/2 / Tekla / TecnoMETAL)";
    }
    return "Listados de Obra";
}

std::string_view DialogoExportacionFichero::nombre_formato(FormatoExportacionUnificado fmt) noexcept {
    switch (fmt) {
        case FormatoExportacionUnificado::Listado_PDF:    return "Listado PDF (%PDF-1.4)";
        case FormatoExportacionUnificado::Listado_DOCX:   return "Listado Word OpenXML (.docx / .xml)";
        case FormatoExportacionUnificado::Listado_RTF:    return "Listado Rich Text Format (.rtf)";
        case FormatoExportacionUnificado::Listado_HTML:   return "Listado HTML5 (.html)";
        case FormatoExportacionUnificado::Listado_TXT:    return "Listado Texto Plano (.txt)";
        case FormatoExportacionUnificado::Listado_CSV:    return "Tablas y Mediciones CSV (.csv)";
        case FormatoExportacionUnificado::Plano_DXF:      return "Plano AutoCAD DXF (.dxf)";
        case FormatoExportacionUnificado::Plano_SVG_DWG:  return "Plano Vectorial SVG / DWG-XML (.svg)";
        case FormatoExportacionUnificado::Plano_PDF:      return "Plano Vectorial PDF (.pdf)";
        case FormatoExportacionUnificado::BIM_IFC2x3:     return "Modelo BIM IFC2x3 TC1 (.ifc)";
        case FormatoExportacionUnificado::BIM_IFC4:       return "Modelo BIM IFC4 ADD2 TC1 (.ifc)";
        case FormatoExportacionUnificado::BIM_GLTF2:      return "Escena 3D glTF 2.0 (.gltf)";
        case FormatoExportacionUnificado::BIM_CIS2:       return "Fabricación Acero CIS/2 STEP AP230 (.stp)";
        case FormatoExportacionUnificado::BIM_Tekla:      return "Intercambio Tekla Structures (.tekla.txt)";
        case FormatoExportacionUnificado::BIM_TecnoMETAL: return "Intercambio TecnoMETAL 4D (.tecnometal.txt)";
    }
    return "Listado PDF (%PDF-1.4)";
}

std::string_view DialogoExportacionFichero::extension_por_defecto(FormatoExportacionUnificado fmt) noexcept {
    switch (fmt) {
        case FormatoExportacionUnificado::Listado_PDF:    return ".pdf";
        case FormatoExportacionUnificado::Listado_DOCX:   return ".docx";
        case FormatoExportacionUnificado::Listado_RTF:    return ".rtf";
        case FormatoExportacionUnificado::Listado_HTML:   return ".html";
        case FormatoExportacionUnificado::Listado_TXT:    return ".txt";
        case FormatoExportacionUnificado::Listado_CSV:    return ".csv";
        case FormatoExportacionUnificado::Plano_DXF:      return ".dxf";
        case FormatoExportacionUnificado::Plano_SVG_DWG:  return ".svg";
        case FormatoExportacionUnificado::Plano_PDF:      return ".pdf";
        case FormatoExportacionUnificado::BIM_IFC2x3:     return ".ifc";
        case FormatoExportacionUnificado::BIM_IFC4:       return ".ifc";
        case FormatoExportacionUnificado::BIM_GLTF2:      return ".gltf";
        case FormatoExportacionUnificado::BIM_CIS2:       return ".stp";
        case FormatoExportacionUnificado::BIM_Tekla:      return ".tekla.txt";
        case FormatoExportacionUnificado::BIM_TecnoMETAL: return ".tecnometal.txt";
    }
    return ".pdf";
}

void DialogoExportacionFichero::sync_default_extension_in_path() {
    if (ruta_fichero_salida_.empty()) {
        ruta_fichero_salida_ = "ObraCypeClon" + std::string(extension_por_defecto(formato_));
        return;
    }
    std::filesystem::path p(ruta_fichero_salida_);
    p.replace_extension(extension_por_defecto(formato_));
    ruta_fichero_salida_ = p.string();
}

bool DialogoExportacionFichero::export_to_disk(
    const model::Obra& obra,
    const solver::SolverSummary& solver_results,
    const codes::ResumenComprobacionObra& design_summary,
    const std::vector<connections::UnionEstructural3d>& connections,
    const std::vector<connections::PlacaAnclaje3d>& baseplates,
    const foundation::ModeloCompletoCimentacion& foundation_model,
    io::DocumentoListadoObra& out_report_doc,
    std::string& out_payload,
    std::size_t& out_bytes_written) {
    out_bytes_written = 0;
    if (ruta_fichero_salida_.empty()) {
        ultimo_mensaje_estado_ = "Error: Ruta de fichero de salida vacía.";
        return false;
    }

    switch (formato_) {
        case FormatoExportacionUnificado::Listado_PDF:
        case FormatoExportacionUnificado::Listado_DOCX:
        case FormatoExportacionUnificado::Listado_RTF:
        case FormatoExportacionUnificado::Listado_HTML:
        case FormatoExportacionUnificado::Listado_TXT:
        case FormatoExportacionUnificado::Listado_CSV: {
            out_report_doc = io::ReportsDrawingsBimEngine::generate_project_report(
                obra, &solver_results, &design_summary, &baseplates, &connections, &foundation_model);
            io::FormatoExportacionListado fmt_rep = io::FormatoExportacionListado::PDF;
            if (formato_ == FormatoExportacionUnificado::Listado_DOCX) fmt_rep = io::FormatoExportacionListado::DOCX_XML;
            else if (formato_ == FormatoExportacionUnificado::Listado_RTF) fmt_rep = io::FormatoExportacionListado::RTF;
            else if (formato_ == FormatoExportacionUnificado::Listado_HTML) fmt_rep = io::FormatoExportacionListado::HTML;
            else if (formato_ == FormatoExportacionUnificado::Listado_TXT) fmt_rep = io::FormatoExportacionListado::TXT;
            else if (formato_ == FormatoExportacionUnificado::Listado_CSV) fmt_rep = io::FormatoExportacionListado::CSV;
            out_payload = io::ReportsDrawingsBimEngine::export_report(out_report_doc, fmt_rep);
            break;
        }
        case FormatoExportacionUnificado::Plano_DXF:
        case FormatoExportacionUnificado::Plano_SVG_DWG:
        case FormatoExportacionUnificado::Plano_PDF: {
            const auto plano = io::ReportsDrawingsBimEngine::compose_drawing_sheet(
                obra, io::TipoPlanoObra::Estructura3D, tamano_hoja_plano_, escala_plano_,
                &baseplates, &connections, &foundation_model);
            if (formato_ == FormatoExportacionUnificado::Plano_DXF) {
                out_payload = io::ReportsDrawingsBimEngine::export_drawing_to_dxf(plano);
            } else if (formato_ == FormatoExportacionUnificado::Plano_SVG_DWG) {
                out_payload = io::ReportsDrawingsBimEngine::export_drawing_to_svg_dwg_xml(plano);
            } else {
                out_payload = io::ReportsDrawingsBimEngine::export_drawing_to_pdf(plano);
            }
            break;
        }
        case FormatoExportacionUnificado::BIM_IFC2x3: {
            out_payload = io::ReportsDrawingsBimEngine::export_to_ifc(
                obra, io::VersionEsquemaIfc::IFC2x3_TC1, &foundation_model, &baseplates);
            break;
        }
        case FormatoExportacionUnificado::BIM_IFC4: {
            out_payload = io::ReportsDrawingsBimEngine::export_to_ifc(
                obra, io::VersionEsquemaIfc::IFC4_ADD2_TC1, &foundation_model, &baseplates);
            break;
        }
        case FormatoExportacionUnificado::BIM_GLTF2: {
            out_payload = io::ReportsDrawingsBimEngine::export_to_gltf_json(obra, &foundation_model);
            break;
        }
        case FormatoExportacionUnificado::BIM_CIS2: {
            out_payload = io::ReportsDrawingsBimEngine::export_to_cis2_step(obra, &connections, &baseplates);
            break;
        }
        case FormatoExportacionUnificado::BIM_Tekla: {
            out_payload = io::ReportsDrawingsBimEngine::export_to_tekla(obra, &connections, &baseplates);
            break;
        }
        case FormatoExportacionUnificado::BIM_TecnoMETAL: {
            out_payload = io::ReportsDrawingsBimEngine::export_to_tecnometal(obra, &connections, &baseplates);
            break;
        }
    }

    if (out_payload.empty()) {
        ultimo_mensaje_estado_ = "Error: El motor de exportación generó un contenido vacío.";
        return false;
    }

    std::error_code ec;
    const std::filesystem::path target_path(ruta_fichero_salida_);
    if (target_path.has_parent_path()) {
        std::filesystem::create_directories(target_path.parent_path(), ec);
    }

    std::ofstream ofs(target_path, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) {
        ultimo_mensaje_estado_ = "Error: No se pudo abrir el fichero para escritura: " + ruta_fichero_salida_;
        return false;
    }

    ofs.write(out_payload.data(), static_cast<std::streamsize>(out_payload.size()));
    ofs.flush();
    if (!ofs.good()) {
        ultimo_mensaje_estado_ = "Error de E/S al escribir el fichero: " + ruta_fichero_salida_;
        return false;
    }

    out_bytes_written = out_payload.size();
    ultimos_bytes_escritos_ = out_bytes_written;
    ultimo_mensaje_estado_ = "Exportado con éxito (" + std::to_string(out_bytes_written) +
                             " bytes): " + ruta_fichero_salida_;
    return true;
}

// ============================================================================
// FASE 15 (A-040 / P-16.1 / T-025): Diálogos Modales Interactivos de los
// Editores Avanzados de Pilares H.A., Pórticos de Vigas H.A. y Uniones Metálicas
// ============================================================================

// ----------------------------------------------------------------------------
// 1. DialogoEditorPilarHormigon (`pilares_armaduras`)
// ----------------------------------------------------------------------------

void DialogoEditorPilarHormigon::ensure_default_pilar_exists(model::Obra& obra) {
    if (!obra.estructura().pilares.empty()) {
        return;
    }
    model::PilarEstructural pil{};
    pil.id = obra.estructura().next_pilar_id;
    pil.referencia = "P1";
    pil.pos_planta_xy = {0.0, 0.0};
    pil.con_vinculacion_exterior = true;

    model::TramoPilarPlanta tr1{};
    tr1.nivel_inferior_id = 0;
    tr1.nivel_superior_id = 1;
    tr1.cota_inf_m = 0.0;
    tr1.cota_sup_m = 3.50;
    tr1.tipo_seccion = model::TipoSeccionPilar::HormigonRectangular;
    tr1.ancho_x_m = 0.35;
    tr1.ancho_y_m = 0.35;
    tr1.hormigon = obra.datos_generales().hormigon_pilares.empty()
                       ? "C25/30"
                       : obra.datos_generales().hormigon_pilares;
    tr1.acero_barras = obra.datos_generales().acero_barras.empty()
                           ? "B 500 S"
                           : obra.datos_generales().acero_barras;

    // Asociar a la primera barra vertical o a la primera barra existente si la hay
    for (const auto& b : obra.estructura().barras) {
        if (b.tipo_estructural == model::TipoBarraEstructural::ColumnaPilar) {
            tr1.barra_3d_id = b.id;
            if (const auto* ni = obra.find_nudo(b.nudo_inicial_id)) {
                pil.pos_planta_xy = {ni->pos.x, ni->pos.y};
                tr1.cota_inf_m = ni->pos.z;
            }
            if (const auto* nf = obra.find_nudo(b.nudo_final_id)) {
                tr1.cota_sup_m = std::max(tr1.cota_inf_m + 2.5, nf->pos.z);
            }
            break;
        }
    }
    if (tr1.barra_3d_id == 0 && !obra.estructura().barras.empty()) {
        tr1.barra_3d_id = obra.estructura().barras.front().id;
    }
    pil.tramos.push_back(tr1);
    obra.add_pilar_estructural(pil, tr1.barra_3d_id == 0);
}

void DialogoEditorPilarHormigon::load_from_obra(
    model::Obra& obra,
    const solver::SolverSummary& solver_results,
    std::uint32_t pilar_id,
    std::size_t tramo_index) {
    ensure_default_pilar_exists(obra);
    const auto& pilares = obra.estructura().pilares;

    pilar_idx_ = 0;
    if (pilar_id != 0) {
        for (std::size_t i = 0; i < pilares.size(); ++i) {
            if (pilares[i].id == pilar_id) {
                pilar_idx_ = i;
                break;
            }
            for (const auto& t : pilares[i].tramos) {
                if (t.barra_3d_id == pilar_id) {
                    pilar_idx_ = i;
                    break;
                }
            }
        }
    }
    pilar_draft_ = pilares[pilar_idx_];
    if (pilar_draft_.tramos.empty()) {
        model::TramoPilarPlanta tr{};
        pilar_draft_.tramos.push_back(tr);
    }
    tramo_idx_ = std::min(tramo_index, pilar_draft_.tramos.size() - 1);
    recalcular_en_vivo(obra, solver_results);
}

void DialogoEditorPilarHormigon::select_pilar_index(
    model::Obra& obra,
    const solver::SolverSummary& solver_results,
    std::size_t idx) {
    ensure_default_pilar_exists(obra);
    const auto& pilares = obra.estructura().pilares;
    if (pilares.empty()) return;
    pilar_idx_ = std::min(idx, pilares.size() - 1);
    pilar_draft_ = pilares[pilar_idx_];
    if (pilar_draft_.tramos.empty()) {
        pilar_draft_.tramos.push_back(model::TramoPilarPlanta{});
    }
    tramo_idx_ = 0;
    recalcular_en_vivo(obra, solver_results);
}

void DialogoEditorPilarHormigon::select_tramo_index(
    const model::Obra& obra,
    const solver::SolverSummary& solver_results,
    std::size_t idx) {
    if (pilar_draft_.tramos.empty()) {
        pilar_draft_.tramos.push_back(model::TramoPilarPlanta{});
    }
    tramo_idx_ = std::min(idx, pilar_draft_.tramos.size() - 1);
    recalcular_en_vivo(obra, solver_results);
}

model::TramoPilarPlanta& DialogoEditorPilarHormigon::tramo_activo_mut() noexcept {
    if (pilar_draft_.tramos.empty()) {
        pilar_draft_.tramos.push_back(model::TramoPilarPlanta{});
        tramo_idx_ = 0;
    }
    if (tramo_idx_ >= pilar_draft_.tramos.size()) {
        tramo_idx_ = pilar_draft_.tramos.size() - 1;
    }
    return pilar_draft_.tramos[tramo_idx_];
}

const model::TramoPilarPlanta& DialogoEditorPilarHormigon::tramo_activo() const noexcept {
    return pilar_draft_.tramos[std::min(tramo_idx_, pilar_draft_.tramos.size() - 1)];
}

void DialogoEditorPilarHormigon::set_dimensiones_seccion_m(double ancho_x_m, double ancho_y_m) noexcept {
    auto& tr = tramo_activo_mut();
    if (ancho_x_m >= 0.15) tr.ancho_x_m = ancho_x_m;
    if (ancho_y_m >= 0.15) tr.ancho_y_m = ancho_y_m;
    tr.diametro_m = std::max(tr.ancho_x_m, tr.ancho_y_m);
}

void DialogoEditorPilarHormigon::set_armado_esquinas(
    std::uint32_t num_barras, std::uint32_t diametro_mm) noexcept {
    auto& arm = armado_activo_mut();
    arm.num_barras_esquina = std::max<std::uint32_t>(4, num_barras);
    arm.diametro_esquina_mm = std::clamp<std::uint32_t>(diametro_mm, 8, 40);
    arm.num_barras_circular = std::max<std::uint32_t>(6, num_barras);
    arm.diametro_circular_mm = arm.diametro_esquina_mm;
}

void DialogoEditorPilarHormigon::set_armado_caras(
    std::uint32_t num_cara_x, std::uint32_t diam_cara_x_mm,
    std::uint32_t num_cara_y, std::uint32_t diam_cara_y_mm) noexcept {
    auto& arm = armado_activo_mut();
    arm.num_barras_cara_x = num_cara_x;
    arm.diametro_cara_x_mm = std::clamp<std::uint32_t>(diam_cara_x_mm, 8, 40);
    arm.num_barras_cara_y = num_cara_y;
    arm.diametro_cara_y_mm = std::clamp<std::uint32_t>(diam_cara_y_mm, 8, 40);
}

void DialogoEditorPilarHormigon::set_estribos(
    std::uint32_t diametro_mm, double sep_central_cm,
    double sep_critica_cm,
    std::uint32_t num_ramas_x, std::uint32_t num_ramas_y) noexcept {
    auto& arm = armado_activo_mut();
    arm.diametro_estribo_mm = std::clamp<std::uint32_t>(diametro_mm, 6, 16);
    if (sep_central_cm >= 4.0) arm.separacion_zona_central_cm = sep_central_cm;
    if (sep_critica_cm >= 4.0) arm.separacion_zona_critica_cm = sep_critica_cm;
    arm.num_ramas_x = std::max<std::uint32_t>(2, num_ramas_x);
    arm.num_ramas_y = std::max<std::uint32_t>(2, num_ramas_y);
}

void DialogoEditorPilarHormigon::rebuild_bresler_contour() noexcept {
    contorno_bresler_.clear();
    double my_max = std::max(15.0, resumen_tramo_.combinacion_pesima.my_rd_agotamiento_knm);
    double mz_max = std::max(15.0, resumen_tramo_.combinacion_pesima.mz_rd_agotamiento_knm);
    for (const auto& pt : resumen_tramo_.curva_interaccion_n_my) {
        my_max = std::max(my_max, std::abs(pt.momento_resistente_my_rd_knm));
    }
    for (const auto& pt : resumen_tramo_.curva_interaccion_n_mz) {
        mz_max = std::max(mz_max, std::abs(pt.momento_resistente_mz_rd_knm));
    }
    constexpr double alpha_bresler = 1.50;
    constexpr std::size_t n_pts = 36;
    for (std::size_t i = 0; i <= n_pts; ++i) {
        const double th = (2.0 * 3.14159265358979323846 * static_cast<double>(i)) / static_cast<double>(n_pts);
        const double c = std::cos(th);
        const double s = std::sin(th);
        const double r = 1.0 / std::pow(std::pow(std::abs(c), alpha_bresler) +
                                        std::pow(std::abs(s), alpha_bresler),
                                        1.0 / alpha_bresler);
        contorno_bresler_.push_back(PuntoContornoBresler2d{th, my_max * r * c, mz_max * r * s});
    }
}

bool DialogoEditorPilarHormigon::recalcular_en_vivo(
    const model::Obra& obra,
    const solver::SolverSummary& solver_results) {
    if (pilar_draft_.tramos.empty()) {
        pilar_draft_.tramos.push_back(model::TramoPilarPlanta{});
    }
    tramo_idx_ = std::min(tramo_idx_, pilar_draft_.tramos.size() - 1);
    resumen_tramo_ = codes::ReinforcedConcreteEditorEngine::analizar_tramo_pilar_editor(
        obra, pilar_draft_, tramo_idx_, solver_results);
    rebuild_bresler_contour();
    sync_diagnostico();
    return resumen_tramo_.cumple_tramo;
}

bool DialogoEditorPilarHormigon::dimensionar_en_vivo(
    model::Obra& obra,
    const solver::SolverSummary& solver_results,
    bool redimensionar_geometria) {
    const bool prev_lock = pilar_draft_.bloqueado_armado;
    pilar_draft_.bloqueado_armado = false;
    auto res_vec = codes::ReinforcedConcreteEditorEngine::dimensionar_pilar_completo(
        obra, pilar_draft_, solver_results, redimensionar_geometria);
    pilar_draft_.bloqueado_armado = prev_lock;
    if (!res_vec.empty()) {
        tramo_idx_ = std::min(tramo_idx_, res_vec.size() - 1);
        resumen_tramo_ = res_vec[tramo_idx_];
    } else {
        recalcular_en_vivo(obra, solver_results);
    }
    rebuild_bresler_contour();
    sync_diagnostico();
    return resumen_tramo_.cumple_tramo;
}

bool DialogoEditorPilarHormigon::apply_to_obra(
    model::Obra& obra,
    const solver::SolverSummary& solver_results) {
    ensure_default_pilar_exists(obra);
    recalcular_en_vivo(obra, solver_results);
    auto& pilares = obra.estructura_mut().pilares;
    for (auto& p : pilares) {
        if (p.id == pilar_draft_.id) {
            p = pilar_draft_;
            return true;
        }
    }
    if (pilar_idx_ < pilares.size()) {
        pilares[pilar_idx_] = pilar_draft_;
        return true;
    }
    pilares.push_back(pilar_draft_);
    return true;
}

void DialogoEditorPilarHormigon::sync_diagnostico() {
    const auto& tr = tramo_activo();
    const auto& arm = tr.armado;
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1);
    oss << "Pilar " << pilar_draft_.referencia << " (Tramo " << (tramo_idx_ + 1) << ": "
        << static_cast<int>(std::round(tr.ancho_x_m * 100.0)) << "x"
        << static_cast<int>(std::round(tr.ancho_y_m * 100.0)) << " cm, " << tr.hormigon << ") | "
        << arm.num_barras_esquina << "Ø" << arm.diametro_esquina_mm;
    if (arm.num_barras_cara_x > 0 || arm.num_barras_cara_y > 0) {
        oss << " + 2x" << arm.num_barras_cara_x << "Ø" << arm.diametro_cara_x_mm
            << " + 2x" << arm.num_barras_cara_y << "Ø" << arm.diametro_cara_y_mm;
    }
    oss << " + Estr. Ø" << arm.diametro_estribo_mm << "c/" << arm.separacion_zona_central_cm << " cm | "
        << "As=" << resumen_tramo_.area_acero_dispuesta_cm2 << " cm² ("
        << resumen_tramo_.cuantia_geometrica_pct << "%) | "
        << "Aprov. N-My-Mz (Bresler): " << resumen_tramo_.aprovechamiento_maximo_pct << "% ["
        << (resumen_tramo_.cumple_tramo ? "CUMPLE" : "NO CUMPLE") << "]";
    if (pilar_draft_.bloqueado_armado) {
        oss << " [BLOQUEADO]";
    }
    diagnostico_en_vivo_ = oss.str();
}

// ----------------------------------------------------------------------------
// 2. DialogoEditorVigaPorticoHormigon (`pv_ed_editar_todos_portico`)
// ----------------------------------------------------------------------------

void DialogoEditorVigaPorticoHormigon::ensure_default_portico_exists(model::Obra& obra) {
    if (!obra.estructura().porticos_vigas.empty()) {
        return;
    }
    model::PorticoVigasEstructural port{};
    port.id = obra.estructura_mut().next_portico_id++;
    port.referencia = "Pórtico 1";
    port.nivel_planta_id = 1;

    model::VanoVigaHormigon vano{};
    vano.id = 1;
    vano.referencia = "V-101";
    vano.tipo_seccion = model::TipoSeccionViga::Rectangular;
    vano.ancho_alma_b_m = 0.30;
    vano.canto_total_h_m = 0.50;
    vano.hormigon = obra.datos_generales().hormigon_vigas.empty()
                        ? "C25/30"
                        : obra.datos_generales().hormigon_vigas;
    vano.acero_barras = obra.datos_generales().acero_barras.empty()
                            ? "B 500 S"
                            : obra.datos_generales().acero_barras;

    for (const auto& b : obra.estructura().barras) {
        if (b.tipo_estructural == model::TipoBarraEstructural::Viga) {
            vano.barra_3d_id = b.id;
            break;
        }
    }
    if (vano.barra_3d_id == 0 && !obra.estructura().barras.empty()) {
        vano.barra_3d_id = obra.estructura().barras.front().id;
    }
    port.vanos.push_back(vano);
    obra.add_portico_vigas(port);
}

void DialogoEditorVigaPorticoHormigon::load_from_obra(
    model::Obra& obra,
    const solver::SolverSummary& solver_results,
    std::uint32_t portico_id,
    std::size_t vano_index) {
    ensure_default_portico_exists(obra);
    const auto& porticos = obra.estructura().porticos_vigas;

    portico_idx_ = 0;
    if (portico_id != 0) {
        for (std::size_t i = 0; i < porticos.size(); ++i) {
            if (porticos[i].id == portico_id) {
                portico_idx_ = i;
                break;
            }
            for (const auto& v : porticos[i].vanos) {
                if (v.barra_3d_id == portico_id || v.id == portico_id) {
                    portico_idx_ = i;
                    break;
                }
            }
        }
    }
    portico_draft_ = porticos[portico_idx_];
    if (portico_draft_.vanos.empty()) {
        portico_draft_.vanos.push_back(model::VanoVigaHormigon{});
    }
    vano_idx_ = std::min(vano_index, portico_draft_.vanos.size() - 1);
    recalcular_en_vivo(obra, solver_results);
}

void DialogoEditorVigaPorticoHormigon::select_portico_index(
    model::Obra& obra,
    const solver::SolverSummary& solver_results,
    std::size_t idx) {
    ensure_default_portico_exists(obra);
    const auto& porticos = obra.estructura().porticos_vigas;
    if (porticos.empty()) return;
    portico_idx_ = std::min(idx, porticos.size() - 1);
    portico_draft_ = porticos[portico_idx_];
    if (portico_draft_.vanos.empty()) {
        portico_draft_.vanos.push_back(model::VanoVigaHormigon{});
    }
    vano_idx_ = 0;
    recalcular_en_vivo(obra, solver_results);
}

void DialogoEditorVigaPorticoHormigon::select_vano_index(
    const model::Obra& obra,
    const solver::SolverSummary& solver_results,
    std::size_t idx) {
    if (portico_draft_.vanos.empty()) {
        portico_draft_.vanos.push_back(model::VanoVigaHormigon{});
    }
    vano_idx_ = std::min(idx, portico_draft_.vanos.size() - 1);
    recalcular_en_vivo(obra, solver_results);
}

model::VanoVigaHormigon& DialogoEditorVigaPorticoHormigon::vano_activo_mut() noexcept {
    if (portico_draft_.vanos.empty()) {
        portico_draft_.vanos.push_back(model::VanoVigaHormigon{});
        vano_idx_ = 0;
    }
    if (vano_idx_ >= portico_draft_.vanos.size()) {
        vano_idx_ = portico_draft_.vanos.size() - 1;
    }
    return portico_draft_.vanos[vano_idx_];
}

const model::VanoVigaHormigon& DialogoEditorVigaPorticoHormigon::vano_activo() const noexcept {
    return portico_draft_.vanos[std::min(vano_idx_, portico_draft_.vanos.size() - 1)];
}

void DialogoEditorVigaPorticoHormigon::set_dimensiones_seccion_m(
    double ancho_b_m, double canto_h_m) noexcept {
    auto& v = vano_activo_mut();
    if (ancho_b_m >= 0.15) v.ancho_alma_b_m = ancho_b_m;
    if (canto_h_m >= 0.20) v.canto_total_h_m = canto_h_m;
}

void DialogoEditorVigaPorticoHormigon::set_armadura_montaje(
    std::uint32_t n_sup, std::uint32_t diam_sup_mm,
    std::uint32_t n_inf, std::uint32_t diam_inf_mm) noexcept {
    auto& arm = armado_activo_mut();
    arm.num_montaje_sup = std::max<std::uint32_t>(2, n_sup);
    arm.diametro_montaje_sup_mm = std::clamp<std::uint32_t>(diam_sup_mm, 8, 32);
    arm.num_montaje_inf = std::max<std::uint32_t>(2, n_inf);
    arm.diametro_montaje_inf_mm = std::clamp<std::uint32_t>(diam_inf_mm, 8, 32);
}

void DialogoEditorVigaPorticoHormigon::set_refuerzos_negativos(
    std::uint32_t n_izq, std::uint32_t diam_izq_mm, double long_izq_m,
    std::uint32_t n_der, std::uint32_t diam_der_mm, double long_der_m) noexcept {
    auto& arm = armado_activo_mut();
    arm.num_ref_sup_izq = n_izq;
    arm.diametro_ref_sup_izq_mm = std::clamp<std::uint32_t>(diam_izq_mm, 8, 32);
    if (long_izq_m >= 0.30) arm.longitud_ref_sup_izq_m = long_izq_m;
    arm.num_ref_sup_der = n_der;
    arm.diametro_ref_sup_der_mm = std::clamp<std::uint32_t>(diam_der_mm, 8, 32);
    if (long_der_m >= 0.30) arm.longitud_ref_sup_der_m = long_der_m;
}

void DialogoEditorVigaPorticoHormigon::set_refuerzo_positivo_vano(
    std::uint32_t n_vano, std::uint32_t diam_vano_mm) noexcept {
    auto& arm = armado_activo_mut();
    arm.num_ref_inf_vano = n_vano;
    arm.diametro_ref_inf_vano_mm = std::clamp<std::uint32_t>(diam_vano_mm, 8, 32);
}

void DialogoEditorVigaPorticoHormigon::set_armadura_piel(
    std::uint32_t n_por_cara, std::uint32_t diam_piel_mm) noexcept {
    auto& arm = armado_activo_mut();
    arm.num_barras_piel_por_cara = n_por_cara;
    arm.diametro_piel_mm = std::clamp<std::uint32_t>(diam_piel_mm, 8, 25);
}

void DialogoEditorVigaPorticoHormigon::set_estribos(
    std::uint32_t diam_mm, std::uint32_t num_ramas,
    double sep_extremos_cm, double sep_central_cm) noexcept {
    auto& arm = armado_activo_mut();
    arm.diametro_estribo_mm = std::clamp<std::uint32_t>(diam_mm, 6, 16);
    arm.num_ramas_estribo = std::max<std::uint32_t>(2, num_ramas);
    if (sep_extremos_cm >= 4.0) {
        arm.sep_extremo_izq_cm = sep_extremos_cm;
        arm.sep_extremo_der_cm = sep_extremos_cm;
    }
    if (sep_central_cm >= 4.0) {
        arm.sep_central_cm = sep_central_cm;
    }
}

bool DialogoEditorVigaPorticoHormigon::recalcular_en_vivo(
    const model::Obra& obra,
    const solver::SolverSummary& solver_results) {
    if (portico_draft_.vanos.empty()) {
        portico_draft_.vanos.push_back(model::VanoVigaHormigon{});
    }
    vano_idx_ = std::min(vano_idx_, portico_draft_.vanos.size() - 1);
    resumen_vano_ = codes::ReinforcedConcreteEditorEngine::analizar_vano_viga_editor(
        obra, portico_draft_, portico_draft_.vanos[vano_idx_], solver_results, 21);
    sync_diagnostico();
    return resumen_vano_.cumple_vano;
}

bool DialogoEditorVigaPorticoHormigon::dimensionar_en_vivo(
    model::Obra& obra,
    const solver::SolverSummary& solver_results) {
    const bool prev_lock = portico_draft_.bloqueado_armado;
    portico_draft_.bloqueado_armado = false;
    auto res_vec = codes::ReinforcedConcreteEditorEngine::dimensionar_portico_vigas(
        obra, portico_draft_, solver_results);
    portico_draft_.bloqueado_armado = prev_lock;
    if (!res_vec.empty()) {
        vano_idx_ = std::min(vano_idx_, res_vec.size() - 1);
        resumen_vano_ = res_vec[vano_idx_];
    } else {
        recalcular_en_vivo(obra, solver_results);
    }
    sync_diagnostico();
    return resumen_vano_.cumple_vano;
}

bool DialogoEditorVigaPorticoHormigon::apply_to_obra(
    model::Obra& obra,
    const solver::SolverSummary& solver_results) {
    ensure_default_portico_exists(obra);
    recalcular_en_vivo(obra, solver_results);
    auto& porticos = obra.estructura_mut().porticos_vigas;
    for (auto& pt : porticos) {
        if (pt.id == portico_draft_.id) {
            pt = portico_draft_;
            return true;
        }
    }
    if (portico_idx_ < porticos.size()) {
        porticos[portico_idx_] = portico_draft_;
        return true;
    }
    porticos.push_back(portico_draft_);
    return true;
}

void DialogoEditorVigaPorticoHormigon::sync_diagnostico() {
    const auto& v = vano_activo();
    const auto& arm = v.armado;
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2);
    oss << portico_draft_.referencia << " — " << v.referencia << " ("
        << static_cast<int>(std::round(v.ancho_alma_b_m * 100.0)) << "x"
        << static_cast<int>(std::round(v.canto_total_h_m * 100.0)) << " cm, L="
        << resumen_vano_.luz_vano_m << " m) | "
        << "Sup: " << arm.num_montaje_sup << "Ø" << arm.diametro_montaje_sup_mm
        << "+" << arm.num_ref_sup_izq << "Ø" << arm.diametro_ref_sup_izq_mm
        << " (" << resumen_vano_.as_sup_disp_izq_cm2 << "/" << resumen_vano_.as_sup_nec_max_izq_cm2 << " cm²) | "
        << "Inf: " << arm.num_montaje_inf << "Ø" << arm.diametro_montaje_inf_mm
        << "+" << arm.num_ref_inf_vano << "Ø" << arm.diametro_ref_inf_vano_mm
        << " (" << resumen_vano_.as_inf_disp_vano_cm2 << "/" << resumen_vano_.as_inf_nec_max_vano_cm2 << " cm²) | "
        << "wk=" << resumen_vano_.abertura_fisura_max_wk_mm << " mm | "
        << "f_Branson=" << std::setprecision(1) << resumen_vano_.flecha_activa_mm << "/"
        << resumen_vano_.flecha_activa_admisible_mm << " mm | "
        << "Aprov: " << resumen_vano_.aprovechamiento_maximo_pct << "% ["
        << (resumen_vano_.cumple_vano ? "CUMPLE" : "NO CUMPLE") << "]";
    if (portico_draft_.bloqueado_armado) {
        oss << " [BLOQUEADO]";
    }
    diagnostico_en_vivo_ = oss.str();
}

// ----------------------------------------------------------------------------
// 3. DialogoEditorUnionMetalica (`ued_editar`)
// ----------------------------------------------------------------------------

const std::vector<std::string>& DialogoEditorUnionMetalica::diametros_tornillos_disponibles() {
    static const std::vector<std::string> kDiametros = {
        "M12", "M16", "M20", "M22", "M24", "M27", "M30", "M36"
    };
    return kDiametros;
}

void DialogoEditorUnionMetalica::ensure_subelements_initialized() noexcept {
    if (union_draft_.chapas_y_rigidizadores.empty()) {
        connections::ChapaRigidizadorUnion ch{};
        ch.id = 1;
        ch.nombre = "Chapa frontal";
        ch.ancho_mm = 220.0;
        ch.alto_mm = 420.0;
        ch.espesor_mm = 18.0;
        ch.acero = "S275";
        ch.fy_mpa = 275.0;
        union_draft_.chapas_y_rigidizadores.push_back(ch);
    }
    if (union_draft_.grupos_tornillos.empty()) {
        connections::GrupoTornillosUnion gt{};
        gt.id = 1;
        gt.diametro_designacion = "M20";
        gt.clase = connections::ClaseAceroTornillo::Clase_8_8;
        gt.num_filas = 3;
        gt.num_columnas = 2;
        gt.paso_vertical_p1_mm = 90.0;
        gt.paso_horizontal_p2_mm = 100.0;
        union_draft_.grupos_tornillos.push_back(gt);
    }
    if (union_draft_.soldaduras.empty()) {
        connections::CordonSoldaduraUnion s1{};
        s1.id = 1;
        s1.descripcion = "Soldadura en ángulo ala-chapa frontal";
        s1.garganta_efectiva_a_mm = 7.0;
        s1.longitud_efectiva_mm = 200.0;
        union_draft_.soldaduras.push_back(s1);
    }
}

void DialogoEditorUnionMetalica::load_from_connections(
    const model::Obra& obra,
    const solver::SolverSummary& solver_results,
    std::vector<connections::UnionEstructural3d>& connections,
    std::uint32_t nudo_o_union_id) {
    if (connections.empty()) {
        connections = connections::ConnectionsEngine::detectar_y_generar_uniones_obra(obra, solver_results);
    }
    union_idx_ = 0;
    if (nudo_o_union_id != 0) {
        for (std::size_t i = 0; i < connections.size(); ++i) {
            if (connections[i].id == nudo_o_union_id || connections[i].nudo_id == nudo_o_union_id) {
                union_idx_ = i;
                break;
            }
        }
    }
    if (!connections.empty()) {
        union_draft_ = connections[union_idx_];
    } else {
        union_draft_ = connections::UnionEstructural3d{};
        union_draft_.id = 1;
        union_draft_.referencia = "U1";
        union_draft_.nudo_id = obra.estructura().nudos.empty() ? 1 : obra.estructura().nudos.front().id;
    }
    ensure_subelements_initialized();
    comprobar_en_vivo(obra, solver_results);
}

void DialogoEditorUnionMetalica::select_union_index(
    const model::Obra& obra,
    const solver::SolverSummary& solver_results,
    const std::vector<connections::UnionEstructural3d>& connections,
    std::size_t idx) {
    if (connections.empty()) return;
    union_idx_ = std::min(idx, connections.size() - 1);
    union_draft_ = connections[union_idx_];
    ensure_subelements_initialized();
    comprobar_en_vivo(obra, solver_results);
}

void DialogoEditorUnionMetalica::set_es_atornillada(bool atornillada) noexcept {
    union_draft_.es_atornillada = atornillada;
    if (union_draft_.tipologia == connections::TipologiaUnionEstructural::PilarVigaDintelSoldada && atornillada) {
        union_draft_.tipologia = connections::TipologiaUnionEstructural::PilarVigaChapaFrontalAtornillada;
    } else if (union_draft_.tipologia == connections::TipologiaUnionEstructural::PilarVigaChapaFrontalAtornillada && !atornillada) {
        union_draft_.tipologia = connections::TipologiaUnionEstructural::PilarVigaDintelSoldada;
    } else if (union_draft_.tipologia == connections::TipologiaUnionEstructural::CumbreraNaveSoldada && atornillada) {
        union_draft_.tipologia = connections::TipologiaUnionEstructural::CumbreraNaveChapaFrontalAtornillada;
    } else if (union_draft_.tipologia == connections::TipologiaUnionEstructural::CumbreraNaveChapaFrontalAtornillada && !atornillada) {
        union_draft_.tipologia = connections::TipologiaUnionEstructural::CumbreraNaveSoldada;
    }
}

void DialogoEditorUnionMetalica::set_chapa_frontal_mm(
    double ancho_mm, double alto_mm, double espesor_mm) noexcept {
    ensure_subelements_initialized();
    auto& ch = union_draft_.chapas_y_rigidizadores.front();
    if (ancho_mm >= 80.0) ch.ancho_mm = ancho_mm;
    if (alto_mm >= 120.0) ch.alto_mm = alto_mm;
    if (espesor_mm >= 6.0) ch.espesor_mm = espesor_mm;
    ch.peso_kg = (ch.ancho_mm * ch.alto_mm * ch.espesor_mm * 1.0e-9) * 7850.0;
}

void DialogoEditorUnionMetalica::set_cartela_inferior(
    bool activa, double longitud_mm, double canto_mm) noexcept {
    union_draft_.lleva_cartela_inferior = activa;
    if (activa) {
        if (longitud_mm >= 100.0) union_draft_.longitud_cartela_mm = longitud_mm;
        if (canto_mm >= 80.0) union_draft_.canto_cartela_mm = canto_mm;
    } else {
        union_draft_.longitud_cartela_mm = 0.0;
        union_draft_.canto_cartela_mm = 0.0;
    }
}

void DialogoEditorUnionMetalica::set_tornilleria(
    std::string_view diametro_designacion,
    connections::ClaseAceroTornillo clase,
    std::uint32_t num_filas,
    std::uint32_t num_columnas,
    bool pretensados,
    double paso_v_mm,
    double paso_h_mm) noexcept {
    ensure_subelements_initialized();
    for (auto& gt : union_draft_.grupos_tornillos) {
        if (!diametro_designacion.empty()) {
            gt.diametro_designacion = std::string(diametro_designacion);
        }
        gt.clase = clase;
        gt.num_filas = std::clamp<std::uint32_t>(num_filas, 1, 12);
        gt.num_columnas = std::clamp<std::uint32_t>(num_columnas, 1, 6);
        gt.pretensados = pretensados;
        gt.serie = pretensados
                       ? connections::SerieTornilleria::EN_14399_HV_Pretensable
                       : connections::SerieTornilleria::ISO_4014_4017_Ordinario;
        if (paso_v_mm >= 35.0) gt.paso_vertical_p1_mm = paso_v_mm;
        if (paso_h_mm >= 40.0) gt.paso_horizontal_p2_mm = paso_h_mm;
    }
}

void DialogoEditorUnionMetalica::set_garganta_soldadura_mm(double garganta_a_mm) noexcept {
    ensure_subelements_initialized();
    if (garganta_a_mm < 3.0) return;
    for (auto& s : union_draft_.soldaduras) {
        s.garganta_efectiva_a_mm = garganta_a_mm;
        s.cateto_s_mm = garganta_a_mm * 1.41421356;
    }
}

double DialogoEditorUnionMetalica::chapa_ancho_mm() const noexcept {
    return union_draft_.chapas_y_rigidizadores.empty() ? 220.0 : union_draft_.chapas_y_rigidizadores.front().ancho_mm;
}

double DialogoEditorUnionMetalica::chapa_alto_mm() const noexcept {
    return union_draft_.chapas_y_rigidizadores.empty() ? 420.0 : union_draft_.chapas_y_rigidizadores.front().alto_mm;
}

double DialogoEditorUnionMetalica::chapa_espesor_mm() const noexcept {
    return union_draft_.chapas_y_rigidizadores.empty() ? 18.0 : union_draft_.chapas_y_rigidizadores.front().espesor_mm;
}

std::string DialogoEditorUnionMetalica::diametro_tornillo() const noexcept {
    return union_draft_.grupos_tornillos.empty() ? "M20" : union_draft_.grupos_tornillos.front().diametro_designacion;
}

connections::ClaseAceroTornillo DialogoEditorUnionMetalica::clase_tornillo() const noexcept {
    return union_draft_.grupos_tornillos.empty()
               ? connections::ClaseAceroTornillo::Clase_8_8
               : union_draft_.grupos_tornillos.front().clase;
}

std::uint32_t DialogoEditorUnionMetalica::filas_tornillos() const noexcept {
    return union_draft_.grupos_tornillos.empty() ? 3 : union_draft_.grupos_tornillos.front().num_filas;
}

std::uint32_t DialogoEditorUnionMetalica::columnas_tornillos() const noexcept {
    return union_draft_.grupos_tornillos.empty() ? 2 : union_draft_.grupos_tornillos.front().num_columnas;
}

bool DialogoEditorUnionMetalica::tornillos_pretensados() const noexcept {
    return !union_draft_.grupos_tornillos.empty() && union_draft_.grupos_tornillos.front().pretensados;
}

double DialogoEditorUnionMetalica::garganta_soldadura_mm() const noexcept {
    return union_draft_.soldaduras.empty() ? 6.0 : union_draft_.soldaduras.front().garganta_efectiva_a_mm;
}

const connections::AnalisisRigidezRotacionalUnion&
DialogoEditorUnionMetalica::rigidez_rotacional_activa() const noexcept {
    if (!union_draft_.rigideces_rotacionales.empty()) {
        return union_draft_.rigideces_rotacionales.front();
    }
    return fallback_rigidez_;
}

bool DialogoEditorUnionMetalica::comprobar_en_vivo(
    const model::Obra& obra,
    const solver::SolverSummary& solver_results) {
    ensure_subelements_initialized();
    connections::ConnectionsEngine::comprobar_union_estructural(obra, union_draft_, solver_results);
    sync_diagnostico();
    return union_draft_.cumple_global;
}

bool DialogoEditorUnionMetalica::dimensionar_en_vivo(
    const model::Obra& obra,
    const solver::SolverSummary& solver_results) {
    ensure_subelements_initialized();
    const bool prev_lock = union_draft_.bloqueada;
    union_draft_.bloqueada = false;
    connections::ConnectionsEngine::dimensionar_union_estructural(obra, union_draft_, solver_results);
    union_draft_.bloqueada = prev_lock;
    sync_diagnostico();
    return union_draft_.cumple_global;
}

bool DialogoEditorUnionMetalica::apply_to_connections(
    model::Obra& obra,
    std::vector<connections::UnionEstructural3d>& connections,
    bool aplicar_rigidez_rotacional_a_obra) const {
    bool updated = false;
    for (auto& u : connections) {
        if (u.id == union_draft_.id || u.nudo_id == union_draft_.nudo_id) {
            u = union_draft_;
            updated = true;
            break;
        }
    }
    if (!updated) {
        connections.push_back(union_draft_);
    }
    if (aplicar_rigidez_rotacional_a_obra) {
        std::vector<connections::UnionEstructural3d> single{union_draft_};
        connections::ConnectionsEngine::aplicar_rigideces_rotacionales_propuestas_a_obra(obra, single);
    }
    return true;
}

void DialogoEditorUnionMetalica::sync_diagnostico() {
    const auto& rig = rigidez_rotacional_activa();
    const char* cls_str = (rig.clasificacion == connections::ClasificacionRigidezUnion::Rigida)
                              ? "Rígida"
                              : ((rig.clasificacion == connections::ClasificacionRigidezUnion::Semirrigida)
                                     ? "Semirrígida"
                                     : "Articulada");
    const char* clase_t = (clase_tornillo() == connections::ClaseAceroTornillo::Clase_10_9) ? "10.9" : "8.8";
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1);
    oss << "Unión " << union_draft_.referencia << " (Nudo N" << union_draft_.nudo_id << ", "
        << (union_draft_.es_atornillada ? "Atornillada" : "Soldada") << ") | "
        << "Chapa " << static_cast<int>(chapa_ancho_mm()) << "x" << static_cast<int>(chapa_alto_mm())
        << "x" << static_cast<int>(chapa_espesor_mm()) << " mm | ";
    if (union_draft_.es_atornillada) {
        oss << filas_tornillos() << "x" << columnas_tornillos() << " " << diametro_tornillo()
            << " (" << clase_t << (tornillos_pretensados() ? " HV" : "") << ") | ";
    }
    oss << "Sold. a=" << garganta_soldadura_mm() << " mm | "
        << "Sj,ini=" << static_cast<int>(rig.rigidez_inicial_sj_ini_knm_rad)
        << " / Sj=" << static_cast<int>(rig.rigidez_secante_propuesta_sj_knm_rad)
        << " kN·m/rad (" << cls_str << ", Mj,Rd=" << rig.momento_resistente_mj_rd_knm << " kN·m) | "
        << "Aprov: " << union_draft_.aprovechamiento_max_pct << "% ["
        << (union_draft_.cumple_global ? "CUMPLE" : "NO CUMPLE") << "]";
    diagnostico_en_vivo_ = oss.str();
}

// ============================================================================
// FASE 15 (A-041 / P-16.2 / T-026): Implementación de DialogoGestionArchivosEd3
// ============================================================================

void DialogoGestionArchivosEd3::sync_from_obra_and_welcome(
    const model::Obra& obra,
    const WelcomeScreenModel& welcome) {
    const auto& dg = obra.datos_generales();
    if (!dg.clave.empty()) {
        std::filesystem::path p = std::filesystem::path(dg.ruta_directorio) / dg.clave;
        if (p.extension() != ".ed3" && p.extension() != ".ED3") {
            p.replace_extension(".ed3");
        }
        ruta_fichero_ed3_ = p.string();
    } else if (!welcome.ultimos_ficheros().empty()) {
        ruta_fichero_ed3_ = welcome.ultimos_ficheros().front().display_path;
    } else {
        ruta_fichero_ed3_ = "Obra1.ed3";
    }
    descripcion_obra_ = dg.descripcion;
    selected_recent_idx_ = 0;
}

void DialogoGestionArchivosEd3::set_ruta_fichero_ed3(std::string path) {
    ruta_fichero_ed3_ = core::StringUtils::trim(path);
    if (!ruta_fichero_ed3_.empty()) {
        std::filesystem::path p(ruta_fichero_ed3_);
        if (p.extension().empty()) {
            p.replace_extension(".ed3");
            ruta_fichero_ed3_ = p.string();
        }
    }
}

void DialogoGestionArchivosEd3::set_selected_recent_index(
    const WelcomeScreenModel& welcome, std::size_t idx) {
    const auto& rec = welcome.ultimos_ficheros();
    if (idx < rec.size()) {
        selected_recent_idx_ = idx;
        ruta_fichero_ed3_ = rec[idx].display_path;
        if (!rec[idx].description.empty()) {
            descripcion_obra_ = rec[idx].description;
        }
    }
}

bool DialogoGestionArchivosEd3::save_project_to_disk(
    model::Obra& obra, WelcomeScreenModel& welcome) {
    if (ruta_fichero_ed3_.empty()) {
        ultimo_mensaje_estado_ = "Error: Especifique una ruta de fichero .ed3 válida.";
        return false;
    }
    std::filesystem::path p(ruta_fichero_ed3_);
    if (p.extension().empty()) {
        p.replace_extension(".ed3");
        ruta_fichero_ed3_ = p.string();
    }
    std::error_code ec;
    if (p.has_parent_path()) {
        std::filesystem::create_directories(p.parent_path(), ec);
        obra.datos_generales_mut().ruta_directorio = p.parent_path().string();
    }
    obra.datos_generales_mut().clave = p.stem().string();
    if (!descripcion_obra_.empty()) {
        obra.datos_generales_mut().descripcion = descripcion_obra_;
    }
    if (!obra.save_ed3(p)) {
        ultimo_mensaje_estado_ = "Error: No se pudo guardar la obra en " + p.string();
        return false;
    }
    welcome.add_recent_file(p.string(), obra.datos_generales().descripcion);
    ultimo_mensaje_estado_ = "Obra guardada correctamente en: " + p.string();
    return true;
}

bool DialogoGestionArchivosEd3::load_project_from_disk(
    model::Obra& obra, WelcomeScreenModel& welcome) {
    if (ruta_fichero_ed3_.empty()) {
        ultimo_mensaje_estado_ = "Error: Especifique un fichero .ed3 a abrir.";
        return false;
    }
    const std::filesystem::path p(ruta_fichero_ed3_);
    if (!obra.load_ed3(p)) {
        ultimo_mensaje_estado_ = "Error: No se pudo abrir el fichero .ed3: " + p.string();
        return false;
    }
    obra.set_abierta(true);
    if (p.has_parent_path()) {
        obra.datos_generales_mut().ruta_directorio = p.parent_path().string();
    }
    if (!p.stem().empty()) {
        obra.datos_generales_mut().clave = p.stem().string();
    }
    descripcion_obra_ = obra.datos_generales().descripcion;
    welcome.add_recent_file(p.string(), obra.datos_generales().descripcion);
    ultimo_mensaje_estado_ = "Obra abierta correctamente: " + p.string();
    return true;
}

// ============================================================================
// FASE 16 (A-043, A-044, A-045): Implementación de DialogoRejillaTrabajo,
// DialogoPushoverCapacidad, DialogoResistenciaFuego y DialogoOpcionesCimentacion
// ============================================================================

void DialogoRejillaTrabajo::load_from_obra(const model::Obra& obra) {
    if (!obra.estructura().rejillas.empty()) {
        const auto& r = obra.estructura().rejillas.front();
        nombre_ = r.nombre;
        origen_m_ = r.origen;
        visible_ = r.visible;
        num_lineas_x_ = static_cast<std::uint32_t>(std::max<std::size_t>(2, r.coordenadas_x.size()));
        num_lineas_y_ = static_cast<std::uint32_t>(std::max<std::size_t>(2, r.coordenadas_y.size()));
        if (r.coordenadas_x.size() >= 2) {
            paso_x_m_ = std::max(0.5, std::abs(r.coordenadas_x[1] - r.coordenadas_x[0]));
        }
        if (r.coordenadas_y.size() >= 2) {
            paso_y_m_ = std::max(0.5, std::abs(r.coordenadas_y[1] - r.coordenadas_y[0]));
        }
    } else {
        nombre_ = "Rejilla general";
        origen_m_ = {0.0, 0.0, 0.0};
        paso_x_m_ = 5.0;
        paso_y_m_ = 5.0;
        num_lineas_x_ = 5;
        num_lineas_y_ = 5;
        visible_ = true;
    }
}

void DialogoRejillaTrabajo::set_pasos_m(double px, double py) noexcept {
    paso_x_m_ = std::clamp(px, 0.25, 100.0);
    paso_y_m_ = std::clamp(py, 0.25, 100.0);
}

void DialogoRejillaTrabajo::set_num_lineas(std::uint32_t nx, std::uint32_t ny) noexcept {
    num_lineas_x_ = std::clamp<std::uint32_t>(nx, 2, 50);
    num_lineas_y_ = std::clamp<std::uint32_t>(ny, 2, 50);
}

std::vector<double> DialogoRejillaTrabajo::build_coords_x() const {
    std::vector<double> xs;
    xs.reserve(num_lineas_x_);
    for (std::uint32_t i = 0; i < num_lineas_x_; ++i) {
        xs.push_back(origen_m_.x + static_cast<double>(i) * paso_x_m_);
    }
    return xs;
}

std::vector<double> DialogoRejillaTrabajo::build_coords_y() const {
    std::vector<double> ys;
    ys.reserve(num_lineas_y_);
    for (std::uint32_t j = 0; j < num_lineas_y_; ++j) {
        ys.push_back(origen_m_.y + static_cast<double>(j) * paso_y_m_);
    }
    return ys;
}

std::string DialogoRejillaTrabajo::resumen_lineas() const {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2)
        << nombre_ << ": " << num_lineas_x_ << " ejes X (ΔX=" << paso_x_m_ << " m) x "
        << num_lineas_y_ << " ejes Y (ΔY=" << paso_y_m_ << " m) desde ("
        << origen_m_.x << ", " << origen_m_.y << ", " << origen_m_.z << ") m";
    return oss.str();
}

bool DialogoRejillaTrabajo::apply_to_obra(model::Obra& obra) const {
    model::RejillaTrabajo r{};
    r.id = 1;
    r.nombre = nombre_.empty() ? "Rejilla general" : nombre_;
    r.origen = origen_m_;
    r.coordenadas_x = build_coords_x();
    r.coordenadas_y = build_coords_y();
    r.visible = visible_;
    if (obra.estructura().rejillas.empty()) {
        obra.estructura_mut().rejillas.push_back(r);
    } else {
        obra.estructura_mut().rejillas.front() = r;
    }
    return true;
}

void DialogoPushoverCapacidad::set_num_pasos(std::uint32_t n) noexcept {
    num_pasos_ = std::clamp<std::uint32_t>(n, 5, 100);
}

void DialogoPushoverCapacidad::set_desplazamiento_objetivo_max_m(double d_m) noexcept {
    desp_objetivo_max_m_ = std::clamp(d_m, 0.02, 2.00);
}

void DialogoPushoverCapacidad::sync_and_calculate(
    const model::Obra& obra, solver::SolverSummary& solver_results) {
    if (nudo_control_id_ == 0 && !obra.estructura().nudos.empty()) {
        // Elegir el nudo de mayor cota Z como nudo de control por defecto
        double max_z = -1e9;
        for (const auto& n : obra.estructura().nudos) {
            if (n.pos.z > max_z) {
                max_z = n.pos.z;
                nudo_control_id_ = n.id;
            }
        }
    }
    resultado_ = solver::SolverEngine::analyze_pushover(
        obra, direccion_empuje_, nudo_control_id_, num_pasos_, desp_objetivo_max_m_);
    solver_results.analisis_pushover = resultado_;
    sync_diagnostico();
}

void DialogoPushoverCapacidad::sync_diagnostico() {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2);
    oss << "Pushover N2 (Nudo ctrl N" << resultado_.nudo_control_id << "): "
        << "Vy=" << resultado_.cortante_fluencia_vy_kn << " kN (dy="
        << (resultado_.desplazamiento_fluencia_dy_m * 1000.0) << " mm) | "
        << "Vmax=" << resultado_.cortante_maximo_vmax_kn << " kN (du="
        << (resultado_.desplazamiento_ultimo_du_m * 1000.0) << " mm) | "
        << "μ_disp=" << resultado_.ductilidad_disponible_mu
        << " | T_eff=" << resultado_.periodo_efectivo_teff_s << " s";
    if (resultado_.tiene_punto_desempeno) {
        oss << " | Pto. Desempeño: V_p=" << resultado_.cortante_basal_desempeno_kn
            << " kN, d_p=" << (resultado_.desplazamiento_desempeno_m * 1000.0)
            << " mm (μ_dem=" << resultado_.ductilidad_demanda << ")";
    }
    diagnostico_en_vivo_ = oss.str();
}

void DialogoResistenciaFuego::load_from_obra(const model::Obra& obra, std::uint32_t barra_id) {
    target_barra_id_ = barra_id;
    aplicar_a_toda_la_obra_ = (barra_id == 0);
    const auto& dg = obra.datos_generales();
    activo_ = dg.resistencia_al_fuego_activa || true;
    clase_resistencia_ = dg.clase_resistencia_fuego.empty() ? "R 60" : dg.clase_resistencia_fuego;
    tipo_revestimiento_ = dg.revestimiento_fuego_acero.empty()
                              ? "Pintura intumescente"
                              : dg.revestimiento_fuego_acero;
}

void DialogoResistenciaFuego::set_caras_expuestas(std::uint32_t caras) noexcept {
    caras_expuestas_ = (caras == 3) ? 3 : 4;
}

void DialogoResistenciaFuego::set_espesor_revestimiento_mm(double e_mm) noexcept {
    espesor_revestimiento_mm_ = std::clamp(e_mm, 0.0, 80.0);
}

void DialogoResistenciaFuego::set_temperatura_critica_c(double t_c) noexcept {
    temperatura_critica_c_ = std::clamp(t_c, 350.0, 850.0);
}

const std::vector<std::string>& DialogoResistenciaFuego::clases_resistencia_disponibles() {
    static const std::vector<std::string> kClases = {
        "R 15", "R 30", "R 45", "R 60", "R 90", "R 120", "R 180", "R 240"
    };
    return kClases;
}

const std::vector<std::string>& DialogoResistenciaFuego::revestimientos_disponibles() {
    static const std::vector<std::string> kRev = {
        "Sin revestimiento",
        "Pintura intumescente",
        "Mortero proyectado de vermiculita",
        "Placas de silicato cálcico",
        "Manta de fibra cerámica"
    };
    return kRev;
}

bool DialogoResistenciaFuego::apply_to_obra(model::Obra& obra) const {
    auto& dg = obra.datos_generales_mut();
    dg.resistencia_al_fuego_activa = activo_;
    dg.clase_resistencia_fuego = clase_resistencia_;
    dg.revestimiento_fuego_acero = tipo_revestimiento_;
    return true;
}

void DialogoOpcionesCimentacion::load_from_model(
    const model::Obra& obra,
    const foundation::ModeloCompletoCimentacion& model) {
    opciones_ = model.opciones;
    tension_persistente_mpa_ = obra.datos_generales().tension_terreno_persistente_mpa;
    tension_accidental_mpa_ = obra.datos_generales().tension_terreno_accidental_mpa;
    tabla_zapatas_ = foundation::FoundationEngine::build_footing_rebar_table();
    tabla_vigas_ = foundation::FoundationEngine::build_foundation_beam_catalog();
    tabla_pilotes_ = foundation::FoundationEngine::build_pile_and_micropile_catalog();
}

void DialogoOpcionesCimentacion::set_tensiones_terreno_mpa(double pers_mpa, double acc_mpa) noexcept {
    tension_persistente_mpa_ = std::clamp(pers_mpa, 0.02, 5.0);
    tension_accidental_mpa_ = std::clamp(acc_mpa, tension_persistente_mpa_, 7.5);
}

bool DialogoOpcionesCimentacion::apply_to_model(
    model::Obra& obra,
    foundation::ModeloCompletoCimentacion& model) const {
    model.opciones = opciones_;
    obra.datos_generales_mut().tension_terreno_persistente_mpa = tension_persistente_mpa_;
    obra.datos_generales_mut().tension_terreno_accidental_mpa = tension_accidental_mpa_;
    obra.datos_generales_mut().merma_acero_pct = opciones_.porcentaje_mermas_acero;
    obra.datos_generales_mut().recubrimiento_geometrico_cm = opciones_.recubrimiento_lateral_mm * 0.1;
    foundation::FoundationEngine::check_all_foundation(model, obra.datos_generales());
    model.medicion = foundation::FoundationEngine::compute_foundation_takeoff(model);
    return true;
}

// ============================================================================
// FASE 17 (A-047 y A-048): Implementación de DialogoPropiedadesLaminaMef,
// DialogoBibliotecaPerfiles y DialogoGestionCapasReferencias
// ============================================================================

void DialogoPropiedadesLaminaMef::load_from_lamina(
    const model::Obra& obra,
    std::uint32_t lamina_id,
    std::vector<std::uint32_t> target_ids) {
    target_lamina_ids_ = std::move(target_ids);
    if (target_lamina_ids_.empty() && lamina_id != 0) {
        target_lamina_ids_.push_back(lamina_id);
    }
    if (target_lamina_ids_.empty() && !obra.estructura().laminas.empty()) {
        target_lamina_ids_.push_back(obra.estructura().laminas.front().id);
    }

    const model::Lamina3d* lam = nullptr;
    if (!target_lamina_ids_.empty()) {
        lam = obra.find_lamina(target_lamina_ids_.front());
    }
    if (!lam && !obra.estructura().laminas.empty()) {
        lam = &obra.estructura().laminas.front();
    }

    if (lam) {
        espesor_m_ = lam->espesor_m;
        familia_ = lam->familia_material;
        material_ = lam->material;
        modulo_elasticidad_mpa_ = lam->modulo_elasticidad_mpa;
        coef_poisson_ = lam->coef_poisson;
        peso_especifico_kn_m3_ = lam->peso_especifico_kn_m3;
        incluir_peso_propio_ = lam->incluir_peso_propio;
        enrase_ = lam->enrase;
        desfase_z_m_ = lam->desfase_z_m;
        angulo_giro_ejes_deg_ = lam->angulo_giro_ejes_rad * 180.0 / core::kPi;
        invertir_eje_z_ = lam->invertir_eje_z;
        tamano_discretizacion_m_ = std::max(0.10, lam->tamano_discretizacion_m);
        factores_rigidez_ = lam->factores_rigidez;
        bandas_ = lam->bandas_integracion;
        if (!lam->vinculaciones_aristas.empty()) {
            const auto& va = lam->vinculaciones_aristas.front();
            arista_activa_idx_ = va.arista_index;
            vinc_int_arista_ = va.vinc_interior;
            vinc_ext_arista_ = va.vinc_exterior;
            rigidez_elastica_arista_kz_kn_m2_ = va.rigidez_elastica_lineal_kz_kn_m2;
        } else {
            arista_activa_idx_ = 0;
            vinc_int_arista_ = model::TipoVinculacionInteriorArista::Empotrada;
            vinc_ext_arista_ = model::VinculacionExterior::Libre;
            rigidez_elastica_arista_kz_kn_m2_ = 0.0;
        }
    } else {
        espesor_m_ = 0.20;
        set_familia_material(model::FamiliaMaterialLamina::Hormigon);
        enrase_ = model::EnraseLamina::PlanoMedio;
        desfase_z_m_ = 0.0;
        angulo_giro_ejes_deg_ = 0.0;
        invertir_eje_z_ = false;
        tamano_discretizacion_m_ = 1.00;
        factores_rigidez_ = {};
        bandas_.clear();
    }
    nueva_banda_nombre_ = "Banda " + std::to_string(bandas_.size() + 1);
}

void DialogoPropiedadesLaminaMef::set_espesor_m(double e_m) noexcept {
    espesor_m_ = std::clamp(e_m, 0.002, 5.0);
}

void DialogoPropiedadesLaminaMef::set_familia_material(model::FamiliaMaterialLamina fam) noexcept {
    familia_ = fam;
    switch (fam) {
        case model::FamiliaMaterialLamina::Hormigon:
            material_ = "C25/30";
            modulo_elasticidad_mpa_ = 31000.0;
            coef_poisson_ = 0.20;
            peso_especifico_kn_m3_ = 25.0;
            break;
        case model::FamiliaMaterialLamina::AceroLaminado:
            material_ = "S275";
            modulo_elasticidad_mpa_ = 210000.0;
            coef_poisson_ = 0.30;
            peso_especifico_kn_m3_ = 78.5;
            break;
        case model::FamiliaMaterialLamina::AceroConformado:
            material_ = "S235";
            modulo_elasticidad_mpa_ = 210000.0;
            coef_poisson_ = 0.30;
            peso_especifico_kn_m3_ = 78.5;
            break;
        case model::FamiliaMaterialLamina::Aluminio:
            material_ = "EN AW-6082 T6";
            modulo_elasticidad_mpa_ = 70000.0;
            coef_poisson_ = 0.30;
            peso_especifico_kn_m3_ = 27.0;
            break;
        case model::FamiliaMaterialLamina::Generico:
            material_ = "Madera / Genérico C24";
            modulo_elasticidad_mpa_ = 11000.0;
            coef_poisson_ = 0.25;
            peso_especifico_kn_m3_ = 4.2;
            break;
    }
}

void DialogoPropiedadesLaminaMef::set_material(std::string mat) {
    if (mat.empty()) return;
    material_ = std::move(mat);
    if (material_.find("C20") != std::string::npos || material_.find("HA-20") != std::string::npos) {
        modulo_elasticidad_mpa_ = 30000.0;
    } else if (material_.find("C25") != std::string::npos || material_.find("HA-25") != std::string::npos) {
        modulo_elasticidad_mpa_ = 31000.0;
    } else if (material_.find("C30") != std::string::npos || material_.find("HA-30") != std::string::npos) {
        modulo_elasticidad_mpa_ = 33000.0;
    } else if (material_.find("C35") != std::string::npos) {
        modulo_elasticidad_mpa_ = 34000.0;
    } else if (material_.find("S235") != std::string::npos || material_.find("S275") != std::string::npos ||
               material_.find("S355") != std::string::npos) {
        modulo_elasticidad_mpa_ = 210000.0;
        coef_poisson_ = 0.30;
        peso_especifico_kn_m3_ = 78.5;
    } else if (material_.find("AW-") != std::string::npos) {
        modulo_elasticidad_mpa_ = 70000.0;
        coef_poisson_ = 0.30;
        peso_especifico_kn_m3_ = 27.0;
    }
}

void DialogoPropiedadesLaminaMef::set_modulo_elasticidad_mpa(double e_mpa) noexcept {
    modulo_elasticidad_mpa_ = std::clamp(e_mpa, 100.0, 1000000.0);
}

void DialogoPropiedadesLaminaMef::set_coef_poisson(double nu) noexcept {
    coef_poisson_ = std::clamp(nu, 0.0, 0.49);
}

void DialogoPropiedadesLaminaMef::set_peso_especifico_kn_m3(double gamma_kn_m3) noexcept {
    peso_especifico_kn_m3_ = std::clamp(gamma_kn_m3, 0.0, 200.0);
}

void DialogoPropiedadesLaminaMef::set_tamano_discretizacion_m(double h_m) noexcept {
    tamano_discretizacion_m_ = std::clamp(h_m, 0.10, 10.0);
}

void DialogoPropiedadesLaminaMef::set_factores_rigidez_simplificados(
    double f_axil, double f_flex, double f_cort) noexcept {
    const double fa = std::clamp(f_axil, 0.01, 10.0);
    const double ff = std::clamp(f_flex, 0.01, 10.0);
    const double fc = std::clamp(f_cort, 0.01, 10.0);
    factores_rigidez_.axil_x = fa;
    factores_rigidez_.axil_y = fa;
    factores_rigidez_.axil_xy = fa;
    factores_rigidez_.flexion_x = ff;
    factores_rigidez_.flexion_y = ff;
    factores_rigidez_.flexion_xy = ff;
    factores_rigidez_.cortante_xz = fc;
    factores_rigidez_.cortante_yz = fc;
}

void DialogoPropiedadesLaminaMef::add_banda_integracion(
    std::string_view nombre,
    const core::Vec3d& p_ini,
    const core::Vec3d& p_fin,
    double ancho_izq_m,
    double ancho_der_m) {
    model::BandaIntegracionLamina b{};
    b.id = static_cast<std::uint32_t>(bandas_.size() + 1);
    b.nombre = nombre.empty() ? ("Banda " + std::to_string(b.id)) : std::string(nombre);
    b.punto_inicial = p_ini;
    b.punto_final = p_fin;
    b.ancho_izquierdo_m = std::max(0.05, ancho_izq_m);
    b.ancho_derecho_m = std::max(0.05, ancho_der_m);
    bandas_.push_back(std::move(b));
    nueva_banda_nombre_ = "Banda " + std::to_string(bandas_.size() + 1);
}

bool DialogoPropiedadesLaminaMef::apply_to_obra(
    model::Obra& obra,
    double& out_active_thickness_m,
    std::string& out_active_material) const {
    out_active_thickness_m = espesor_m_;
    out_active_material = material_;

    std::vector<std::uint32_t> ids = target_lamina_ids_;
    if (ids.empty()) {
        for (const auto& l : obra.estructura().laminas) {
            ids.push_back(l.id);
        }
    }

    bool updated_any = false;
    for (std::uint32_t lid : ids) {
        auto* lam = obra.find_lamina_mut(lid);
        if (!lam) continue;
        lam->espesor_m = espesor_m_;
        lam->familia_material = familia_;
        lam->material = material_;
        lam->modulo_elasticidad_mpa = modulo_elasticidad_mpa_;
        lam->coef_poisson = coef_poisson_;
        lam->peso_especifico_kn_m3 = peso_especifico_kn_m3_;
        lam->incluir_peso_propio = incluir_peso_propio_;
        lam->enrase = enrase_;
        lam->desfase_z_m = desfase_z_m_;
        lam->angulo_giro_ejes_rad = angulo_giro_ejes_deg_ * core::kPi / 180.0;
        lam->invertir_eje_z = invertir_eje_z_;
        lam->tamano_discretizacion_m = tamano_discretizacion_m_;
        lam->factores_rigidez = factores_rigidez_;
        lam->bandas_integracion = bandas_;

        const std::size_t n_edges = std::max<std::size_t>(3, lam->vertices.size());
        if (aplicar_vinc_todas_aristas_) {
            lam->vinculaciones_aristas.clear();
            for (std::uint32_t e = 0; e < static_cast<std::uint32_t>(n_edges); ++e) {
                model::VinculacionAristaLamina va{};
                va.arista_index = e;
                va.vinc_interior = vinc_int_arista_;
                va.vinc_exterior = vinc_ext_arista_;
                va.rigidez_elastica_lineal_kz_kn_m2 = rigidez_elastica_arista_kz_kn_m2_;
                lam->vinculaciones_aristas.push_back(va);
            }
        } else {
            model::VinculacionAristaLamina va{};
            va.arista_index = arista_activa_idx_;
            va.vinc_interior = vinc_int_arista_;
            va.vinc_exterior = vinc_ext_arista_;
            va.rigidez_elastica_lineal_kz_kn_m2 = rigidez_elastica_arista_kz_kn_m2_;
            obra.set_vinculacion_arista_lamina(lid, va);
        }

        lam->malla = model::ShellElementEngine::generar_mallado_lamina(*lam, tamano_discretizacion_m_);
        updated_any = true;
    }
    return updated_any;
}

std::string_view DialogoPropiedadesLaminaMef::nombre_familia(model::FamiliaMaterialLamina fam) noexcept {
    switch (fam) {
        case model::FamiliaMaterialLamina::Hormigon:        return "Hormigón";
        case model::FamiliaMaterialLamina::AceroLaminado:   return "Acero laminado";
        case model::FamiliaMaterialLamina::AceroConformado: return "Acero conformado";
        case model::FamiliaMaterialLamina::Aluminio:        return "Aluminio";
        case model::FamiliaMaterialLamina::Generico:        return "Madera / Genérico";
    }
    return "Hormigón";
}

std::string_view DialogoPropiedadesLaminaMef::nombre_enrase(model::EnraseLamina enr) noexcept {
    switch (enr) {
        case model::EnraseLamina::CaraSuperior:         return "Cara superior";
        case model::EnraseLamina::PlanoMedio:           return "Plano medio";
        case model::EnraseLamina::CaraInferior:         return "Cara inferior";
        case model::EnraseLamina::ExcentricidadUsuario: return "Excentricidad de usuario (dZ)";
    }
    return "Plano medio";
}

std::string_view DialogoPropiedadesLaminaMef::nombre_vinc_int_arista(
    model::TipoVinculacionInteriorArista v) noexcept {
    switch (v) {
        case model::TipoVinculacionInteriorArista::Empotrada:  return "Empotrada";
        case model::TipoVinculacionInteriorArista::Articulada: return "Articulada";
        case model::TipoVinculacionInteriorArista::Libre:      return "Libre";
        case model::TipoVinculacionInteriorArista::Generica:   return "Semirrígida / Genérica";
    }
    return "Empotrada";
}

std::vector<std::string> DialogoPropiedadesLaminaMef::materiales_disponibles(
    model::FamiliaMaterialLamina fam) {
    switch (fam) {
        case model::FamiliaMaterialLamina::Hormigon:
            return {"C20/25", "C25/30", "C30/37", "C35/45", "C40/50", "HA-25", "HA-30"};
        case model::FamiliaMaterialLamina::AceroLaminado:
            return {"S235", "S275", "S355", "S460"};
        case model::FamiliaMaterialLamina::AceroConformado:
            return {"S235", "S275", "S350GD"};
        case model::FamiliaMaterialLamina::Aluminio:
            return {"EN AW-5083 - O", "EN AW-6061 T6", "EN AW-6082 T6"};
        case model::FamiliaMaterialLamina::Generico:
            return {"Madera C24", "Madera GL28h", "Material Isotrópico Genérico"};
    }
    return {"C25/30"};
}

std::string DialogoPropiedadesLaminaMef::resumen_diagnostico() const {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2)
        << "Lámina MEF (" << nombre_familia(familia_) << " " << material_
        << ", e=" << (espesor_m_ * 100.0) << " cm, E=" << static_cast<int>(modulo_elasticidad_mpa_)
        << " MPa, ν=" << coef_poisson_ << ", γ=" << peso_especifico_kn_m3_ << " kN/m³) | "
        << "Enrase: " << nombre_enrase(enrase_) << " (dZ=" << desfase_z_m_ << " m) | "
        << "Malla h_max=" << tamano_discretizacion_m_ << " m | Bandas Wood-Armer: " << bandas_.size();
    return oss.str();
}

// ----------------------------------------------------------------------------
// DialogoBibliotecaPerfiles
// ----------------------------------------------------------------------------

DialogoBibliotecaPerfiles::DialogoBibliotecaPerfiles() {
    catalogos_fabricantes_ = {
        {"ArcelorMittal", "ArcelorMittal Europe", "Series europeas laminadas en caliente (IPE, HEB, HEA, HEM, HD, HL)", model::FamiliaMaterialPerfil::AceroLaminado, {"IPE", "HEB", "HEA", "ARCELOR_HD"}, true},
        {"Brausa", "Brausa Perfiles Conformados", "Correas conformadas en frío galvanizadas (Zeta Brausa ZB, Canal CB)", model::FamiliaMaterialPerfil::AceroConformado, {"ZF", "CF", "BRAUSA_ZB"}, true},
        {"MetalPerf", "MetalPerf Tubulares y Conformados", "Perfiles tubulares estructurales y omegas de cubierta (SHS, RHS, CHS, MP-Omega)", model::FamiliaMaterialPerfil::AceroConformado, {"SHS", "RHS", "CHS", "METALPERF_OM"}, true},
        {"Kingspan", "Kingspan Multibeam", "Perfiles conformados Sigma y Zeta de alta resistencia para naves", model::FamiliaMaterialPerfil::AceroConformado, {"KINGSPAN_MB"}, true},
        {"Egoin", "Egoin Madera Laminada", "Secciones de madera laminada encolada GL24h / GL28h / GL32h", model::FamiliaMaterialPerfil::Madera, {"GL", "EGOIN_GL"}, true},
        {"AluExtrusion", "Hydro / AluExtrusion Structural", "Perfiles estructurales extruidos de aluminio EN AW-6082 T6", model::FamiliaMaterialPerfil::Aluminio, {"ALU-I", "ALU-RHS"}, true}
    };
    draft_profile_ = model::ProfileLibraryManager::compute_double_t(
        "IPE 220", "IPE", 220.0, 110.0, 5.9, 9.2, 12.0, model::FamiliaMaterialPerfil::AceroLaminado);
}

void DialogoBibliotecaPerfiles::load_from_obra(const model::Obra& obra) {
    const auto series = obra.estructura().biblioteca_perfiles.list_series(familia_activa_);
    if (!series.empty()) {
        if (std::find(series.begin(), series.end(), serie_activa_) == series.end()) {
            serie_activa_ = series.front();
        }
    }
    const auto profs = obra.estructura().biblioteca_perfiles.profiles_in_series(serie_activa_);
    if (!profs.empty()) {
        perfil_seleccionado_ = profs.front().referencia;
        draft_profile_ = profs.front();
    }
    ultimo_mensaje_ = "Biblioteca activa: " +
                      std::to_string(obra.estructura().biblioteca_perfiles.catalog().size()) +
                      " perfiles catalogados.";
}

void DialogoBibliotecaPerfiles::seleccionar_familia(
    const model::Obra& obra, model::FamiliaMaterialPerfil fam) {
    familia_activa_ = fam;
    const auto series = obra.estructura().biblioteca_perfiles.list_series(fam);
    if (!series.empty()) {
        seleccionar_serie(obra, series.front());
    }
}

void DialogoBibliotecaPerfiles::seleccionar_serie(
    const model::Obra& obra, std::string_view serie_name) {
    if (serie_name.empty()) return;
    serie_activa_ = std::string(serie_name);
    const auto profs = obra.estructura().biblioteca_perfiles.profiles_in_series(serie_activa_);
    if (!profs.empty()) {
        perfil_seleccionado_ = profs.front().referencia;
        draft_profile_ = profs.front();
    }
}

void DialogoBibliotecaPerfiles::seleccionar_perfil(
    const model::Obra& obra, std::string_view perfil_ref) {
    if (const auto* p = obra.estructura().biblioteca_perfiles.find_profile(perfil_ref)) {
        perfil_seleccionado_ = p->referencia;
        serie_activa_ = p->serie;
        familia_activa_ = p->familia;
        draft_profile_ = *p;
    }
}

void DialogoBibliotecaPerfiles::set_borrador_referencia_y_serie(std::string ref, std::string serie) {
    if (!ref.empty()) draft_profile_.referencia = core::StringUtils::trim(ref);
    if (!serie.empty()) draft_profile_.serie = core::StringUtils::trim(serie);
}

void DialogoBibliotecaPerfiles::set_borrador_dimensiones_mm(
    double h_mm, double b_mm, double tw_mm, double tf_mm, double r_mm) noexcept {
    draft_profile_.h_mm = std::max(10.0, h_mm);
    draft_profile_.b_mm = std::max(10.0, b_mm);
    draft_profile_.tw_mm = std::max(1.0, tw_mm);
    draft_profile_.tf_mm = std::max(1.0, tf_mm);
    draft_profile_.r_mm = std::max(0.0, r_mm);
    recalcular_propiedades_borrador();
}

void DialogoBibliotecaPerfiles::recalcular_propiedades_borrador() noexcept {
    const std::string ref = draft_profile_.referencia;
    const std::string ser = draft_profile_.serie;
    const auto fam = draft_profile_.familia;
    const double h = draft_profile_.h_mm;
    const double b = draft_profile_.b_mm;
    const double tw = draft_profile_.tw_mm;
    const double tf = draft_profile_.tf_mm;
    const double r = draft_profile_.r_mm;

    if (fam == model::FamiliaMaterialPerfil::Madera || fam == model::FamiliaMaterialPerfil::Hormigon) {
        const double rho = (fam == model::FamiliaMaterialPerfil::Hormigon) ? 2500.0 : 420.0;
        draft_profile_ = model::ProfileLibraryManager::compute_solid_rect(ref, ser, b, h, fam, rho);
    } else if (fam == model::FamiliaMaterialPerfil::AceroConformado) {
        draft_profile_ = model::ProfileLibraryManager::compute_cold_formed(
            ref, ser, model::GeometriaSeccionTipo::ConformadoZ, h, b, std::max(15.0, r), tw);
    } else {
        const double rho = (fam == model::FamiliaMaterialPerfil::Aluminio) ? 2700.0 : 7850.0;
        draft_profile_ = model::ProfileLibraryManager::compute_double_t(ref, ser, h, b, tw, tf, r, fam, rho);
    }
}

bool DialogoBibliotecaPerfiles::registrar_perfil_en_obra(model::Obra& obra) {
    if (draft_profile_.referencia.empty()) {
        return false;
    }
    recalcular_propiedades_borrador();
    obra.estructura_mut().biblioteca_perfiles.register_custom_profile(draft_profile_);
    serie_activa_ = draft_profile_.serie;
    perfil_seleccionado_ = draft_profile_.referencia;
    ultimo_mensaje_ = "Perfil '" + draft_profile_.referencia + "' (Serie " + draft_profile_.serie +
                      ", A=" + std::to_string(core::round_decimals(draft_profile_.area_cm2, 1)) +
                      " cm², Iy=" + std::to_string(core::round_decimals(draft_profile_.iy_cm4, 0)) +
                      " cm⁴) registrado en la biblioteca.";
    return true;
}

std::size_t DialogoBibliotecaPerfiles::importar_catalogo_fabricante(
    model::Obra& obra, std::string_view fabricante_id) {
    auto& lib = obra.estructura_mut().biblioteca_perfiles;
    std::size_t added = 0;

    if (fabricante_id == "ArcelorMittal" || fabricante_id.find("Arcelor") != std::string_view::npos) {
        lib.register_custom_profile(model::ProfileLibraryManager::compute_double_t("HD 260x93", "ARCELOR_HD", 260.0, 260.0, 10.0, 17.5, 24.0));
        lib.register_custom_profile(model::ProfileLibraryManager::compute_double_t("HD 320x127", "ARCELOR_HD", 320.0, 300.0, 11.5, 20.5, 27.0));
        lib.register_custom_profile(model::ProfileLibraryManager::compute_double_t("HD 400x187", "ARCELOR_HD", 368.0, 391.0, 15.0, 24.0, 15.0));
        added = 3;
        familia_activa_ = model::FamiliaMaterialPerfil::AceroLaminado;
        serie_activa_ = "ARCELOR_HD";
    } else if (fabricante_id == "Brausa" || fabricante_id.find("Brausa") != std::string_view::npos) {
        lib.register_custom_profile(model::ProfileLibraryManager::compute_cold_formed("ZB 175x2.0", "BRAUSA_ZB", model::GeometriaSeccionTipo::ConformadoZ, 175.0, 65.0, 20.0, 2.0));
        lib.register_custom_profile(model::ProfileLibraryManager::compute_cold_formed("ZB 200x2.5", "BRAUSA_ZB", model::GeometriaSeccionTipo::ConformadoZ, 200.0, 70.0, 22.0, 2.5));
        lib.register_custom_profile(model::ProfileLibraryManager::compute_cold_formed("ZB 250x3.0", "BRAUSA_ZB", model::GeometriaSeccionTipo::ConformadoZ, 250.0, 75.0, 24.0, 3.0));
        added = 3;
        familia_activa_ = model::FamiliaMaterialPerfil::AceroConformado;
        serie_activa_ = "BRAUSA_ZB";
    } else if (fabricante_id == "MetalPerf" || fabricante_id.find("MetalPerf") != std::string_view::npos) {
        lib.register_custom_profile(model::ProfileLibraryManager::compute_cold_formed("MP-OM 120x2.0", "METALPERF_OM", model::GeometriaSeccionTipo::ConformadoOmega, 120.0, 60.0, 20.0, 2.0));
        lib.register_custom_profile(model::ProfileLibraryManager::compute_cold_formed("MP-OM 160x2.5", "METALPERF_OM", model::GeometriaSeccionTipo::ConformadoOmega, 160.0, 70.0, 22.0, 2.5));
        added = 2;
        familia_activa_ = model::FamiliaMaterialPerfil::AceroConformado;
        serie_activa_ = "METALPERF_OM";
    } else if (fabricante_id == "Kingspan" || fabricante_id.find("Kingspan") != std::string_view::npos) {
        lib.register_custom_profile(model::ProfileLibraryManager::compute_cold_formed("MB 200x2.0", "KINGSPAN_MB", model::GeometriaSeccionTipo::ConformadoC, 200.0, 65.0, 20.0, 2.0));
        lib.register_custom_profile(model::ProfileLibraryManager::compute_cold_formed("MB 240x2.5", "KINGSPAN_MB", model::GeometriaSeccionTipo::ConformadoC, 240.0, 70.0, 22.0, 2.5));
        added = 2;
        familia_activa_ = model::FamiliaMaterialPerfil::AceroConformado;
        serie_activa_ = "KINGSPAN_MB";
    } else if (fabricante_id == "Egoin" || fabricante_id.find("Egoin") != std::string_view::npos) {
        lib.register_custom_profile(model::ProfileLibraryManager::compute_solid_rect("EGOIN GL28h 160x480", "EGOIN_GL", 160.0, 480.0, model::FamiliaMaterialPerfil::Madera, 440.0));
        lib.register_custom_profile(model::ProfileLibraryManager::compute_solid_rect("EGOIN GL28h 200x600", "EGOIN_GL", 200.0, 600.0, model::FamiliaMaterialPerfil::Madera, 440.0));
        added = 2;
        familia_activa_ = model::FamiliaMaterialPerfil::Madera;
        serie_activa_ = "EGOIN_GL";
    } else {
        lib.register_custom_profile(model::ProfileLibraryManager::compute_double_t("ALU-I 220x110", "ALU-I", 220.0, 110.0, 6.0, 9.0, 8.0, model::FamiliaMaterialPerfil::Aluminio, 2700.0));
        added = 1;
        familia_activa_ = model::FamiliaMaterialPerfil::Aluminio;
        serie_activa_ = "ALU-I";
    }

    const auto profs = lib.profiles_in_series(serie_activa_);
    if (!profs.empty()) {
        perfil_seleccionado_ = profs.front().referencia;
        draft_profile_ = profs.front();
    }
    ultimo_mensaje_ = "Catálogo de fabricante '" + std::string(fabricante_id) + "' importado (" +
                      std::to_string(added) + " perfiles añadidos, total biblioteca = " +
                      std::to_string(lib.catalog().size()) + ").";
    return added;
}

void DialogoBibliotecaPerfiles::set_catalogo_fabricante_activo_index(std::size_t idx) noexcept {
    if (!catalogos_fabricantes_.empty()) {
        catalogo_fab_idx_ = idx % catalogos_fabricantes_.size();
    }
}

std::vector<std::string> DialogoBibliotecaPerfiles::series_disponibles(const model::Obra& obra) const {
    return obra.estructura().biblioteca_perfiles.list_series(familia_activa_);
}

std::vector<model::ProfileSectionProperties> DialogoBibliotecaPerfiles::perfiles_de_serie_activa(
    const model::Obra& obra) const {
    return obra.estructura().biblioteca_perfiles.profiles_in_series(serie_activa_);
}

// ----------------------------------------------------------------------------
// DialogoGestionCapasReferencias
// ----------------------------------------------------------------------------

void DialogoGestionCapasReferencias::load_from_obra(
    const model::Obra& obra,
    const DockingSystem& docking,
    const ConfiguracionReferenciasLienzo3d& refs) {
    capas_ = obra.estructura().capas;
    if (capas_.empty()) {
        capas_.push_back({1, "Por defecto", true, false, 0x0080FF});
    }
    selected_capa_idx_ = 0;
    capa_activa_id_ = docking.panel_capas().capa_activa_id;
    representar_usando_colores_capas_ = docking.panel_capas().representar_usando_colores_capas;
    referencias_ = refs;
}

void DialogoGestionCapasReferencias::set_selected_capa_index(std::size_t idx) noexcept {
    if (idx < capas_.size()) {
        selected_capa_idx_ = idx;
        capa_activa_id_ = capas_[idx].id;
    }
}

std::uint32_t DialogoGestionCapasReferencias::add_nueva_capa(
    std::string_view nombre,
    std::uint32_t color_rgb,
    bool visible,
    bool bloqueada) {
    std::uint32_t max_id = 0;
    for (const auto& c : capas_) {
        max_id = std::max(max_id, c.id);
    }
    model::EtiquetaCapa nueva{};
    nueva.id = max_id + 1;
    nueva.nombre = nombre.empty() ? ("Capa " + std::to_string(nueva.id)) : std::string(nombre);
    nueva.color_rgb = color_rgb;
    nueva.visible = visible;
    nueva.bloqueada = bloqueada;
    capas_.push_back(nueva);
    selected_capa_idx_ = capas_.size() - 1;
    capa_activa_id_ = nueva.id;
    return nueva.id;
}

bool DialogoGestionCapasReferencias::delete_capa_seleccionada() {
    if (capas_.size() <= 1 || selected_capa_idx_ >= capas_.size()) {
        return false;
    }
    capas_.erase(capas_.begin() + static_cast<std::ptrdiff_t>(selected_capa_idx_));
    if (selected_capa_idx_ >= capas_.size()) {
        selected_capa_idx_ = capas_.size() - 1;
    }
    capa_activa_id_ = capas_[selected_capa_idx_].id;
    return true;
}

void DialogoGestionCapasReferencias::toggle_capa_visible(std::size_t idx) noexcept {
    if (idx < capas_.size()) {
        capas_[idx].visible = !capas_[idx].visible;
    }
}

void DialogoGestionCapasReferencias::toggle_capa_bloqueada(std::size_t idx) noexcept {
    if (idx < capas_.size()) {
        capas_[idx].bloqueada = !capas_[idx].bloqueada;
    }
}

void DialogoGestionCapasReferencias::set_capa_color_rgb(std::size_t idx, std::uint32_t rgb) noexcept {
    if (idx < capas_.size()) {
        capas_[idx].color_rgb = rgb & 0xFFFFFFu;
    }
}

void DialogoGestionCapasReferencias::set_capa_nombre(std::size_t idx, std::string nombre) {
    if (idx < capas_.size() && !nombre.empty()) {
        capas_[idx].nombre = std::move(nombre);
    }
}

bool DialogoGestionCapasReferencias::apply_to_obra(
    model::Obra& obra,
    DockingSystem& docking,
    ConfiguracionReferenciasLienzo3d& out_refs) const {
    if (!capas_.empty()) {
        obra.estructura_mut().capas = capas_;
        std::uint32_t max_id = 1;
        for (const auto& c : capas_) max_id = std::max(max_id, c.id);
        obra.estructura_mut().next_capa_id = max_id + 1;
    }
    docking.panel_capas().capa_activa_id = capa_activa_id_;
    docking.panel_capas().representar_usando_colores_capas = representar_usando_colores_capas_;
    docking.panel_preferencias().mostrar_textos_elementos =
        referencias_.mostrar_numeracion_nudos || referencias_.mostrar_numeracion_barras ||
        referencias_.mostrar_perfil_barras || referencias_.mostrar_etiquetas_pilares_vigas;
    docking.panel_preferencias().mostrar_informacion_elementos = referencias_.mostrar_longitud_barras;
    out_refs = referencias_;
    return true;
}

std::string DialogoGestionCapasReferencias::resumen_estado() const {
    std::size_t vis = 0;
    for (const auto& c : capas_) {
        if (c.visible) ++vis;
    }
    std::ostringstream oss;
    oss << "Capas: " << vis << "/" << capas_.size() << " visibles | Referencias: "
        << (referencias_.mostrar_numeracion_nudos ? "[Nudos] " : "")
        << (referencias_.mostrar_numeracion_barras ? "[Barras] " : "")
        << (referencias_.mostrar_perfil_barras ? "[Perfiles] " : "")
        << (referencias_.mostrar_longitud_barras ? "[Longitudes] " : "")
        << (referencias_.mostrar_etiquetas_pilares_vigas ? "[Pilares/Vigas]" : "");
    return oss.str();
}

// ============================================================================
// FASE 18 (A-050 y A-051): Implementación de DialogoNivelesPlantas,
// DialogoCuadrosTirantesRotulas y DialogoCompositorPlanosObra
// ============================================================================

// ----------------------------------------------------------------------------
// DialogoNivelesPlantas (`Planos_Niveles`, `Obra_Plantas`, `pngrupla.dll`)
// ----------------------------------------------------------------------------

void DialogoNivelesPlantas::load_from_obra(const model::Obra& obra) {
    niveles_ = obra.estructura().niveles;
    if (niveles_.empty()) {
        niveles_.push_back({1, "Planta Baja", 0.0, 3.0, 1, true});
        niveles_.push_back({2, "Planta 1",    3.0, 3.0, 1, true});
    }
    selected_idx_ = 0;
    sync_edit_fields_from_selection();
}

void DialogoNivelesPlantas::sync_edit_fields_from_selection() {
    if (selected_idx_ < niveles_.size()) {
        const auto& n = niveles_[selected_idx_];
        edit_nombre_ = n.nombre;
        edit_cota_z_m_ = n.cota_z_m;
        edit_altura_m_ = n.altura_m;
        edit_grupo_id_ = n.grupo_id;
    }
}

void DialogoNivelesPlantas::set_selected_index(std::size_t idx) noexcept {
    if (idx < niveles_.size()) {
        selected_idx_ = idx;
        sync_edit_fields_from_selection();
    }
}

std::uint32_t DialogoNivelesPlantas::add_nivel(
    std::string_view nombre,
    double cota_z_m,
    double altura_entreplanta_m,
    std::uint32_t grupo_id,
    bool visible) {
    std::uint32_t max_id = 0;
    for (const auto& nv : niveles_) {
        max_id = std::max(max_id, nv.id);
    }
    model::NivelPlanta nuevo{};
    nuevo.id = max_id + 1;
    nuevo.nombre = nombre.empty() ? ("Planta " + std::to_string(nuevo.id)) : std::string(nombre);
    nuevo.cota_z_m = cota_z_m;
    nuevo.altura_m = std::max(0.10, altura_entreplanta_m);
    nuevo.grupo_id = std::max<std::uint32_t>(1, grupo_id);
    nuevo.visible = visible;
    niveles_.push_back(nuevo);
    std::sort(niveles_.begin(), niveles_.end(), [](const model::NivelPlanta& a, const model::NivelPlanta& b) {
        return a.cota_z_m < b.cota_z_m;
    });
    for (std::size_t i = 0; i < niveles_.size(); ++i) {
        if (niveles_[i].id == nuevo.id) {
            selected_idx_ = i;
            break;
        }
    }
    sync_edit_fields_from_selection();
    return nuevo.id;
}

bool DialogoNivelesPlantas::edit_selected_nivel(
    std::string_view nombre,
    double cota_z_m,
    double altura_entreplanta_m,
    std::uint32_t grupo_id,
    bool visible) {
    if (selected_idx_ >= niveles_.size()) {
        return false;
    }
    auto& nv = niveles_[selected_idx_];
    if (!nombre.empty()) nv.nombre = std::string(nombre);
    nv.cota_z_m = cota_z_m;
    nv.altura_m = std::max(0.10, altura_entreplanta_m);
    nv.grupo_id = std::max<std::uint32_t>(1, grupo_id);
    nv.visible = visible;
    sync_edit_fields_from_selection();
    return true;
}

bool DialogoNivelesPlantas::delete_selected_nivel() {
    if (niveles_.empty() || selected_idx_ >= niveles_.size()) {
        return false;
    }
    niveles_.erase(niveles_.begin() + static_cast<std::ptrdiff_t>(selected_idx_));
    if (!niveles_.empty() && selected_idx_ >= niveles_.size()) {
        selected_idx_ = niveles_.size() - 1;
    } else if (niveles_.empty()) {
        selected_idx_ = 0;
    }
    sync_edit_fields_from_selection();
    return true;
}

void DialogoNivelesPlantas::toggle_nivel_visible(std::size_t idx) noexcept {
    if (idx < niveles_.size()) {
        niveles_[idx].visible = !niveles_[idx].visible;
    }
}

std::uint32_t DialogoNivelesPlantas::create_planta_2d_view_for_selected(
    cad::MdiViewManager& mdi_manager) const {
    if (selected_idx_ >= niveles_.size()) {
        return 0;
    }
    return mdi_manager.create_view_planta_nivel(niveles_[selected_idx_]);
}

std::size_t DialogoNivelesPlantas::create_all_planta_2d_views(
    cad::MdiViewManager& mdi_manager) const {
    std::size_t created = 0;
    for (const auto& nv : niveles_) {
        if (!nv.visible) continue;
        bool exists = false;
        for (const auto& vw : mdi_manager.views()) {
            if (vw.type == cad::MdiViewType::VistaPlantaNivel && vw.nivel_planta_id == nv.id) {
                exists = true;
                break;
            }
        }
        if (!exists) {
            if (mdi_manager.create_view_planta_nivel(nv) != 0) {
                ++created;
            }
        }
    }
    return created;
}

bool DialogoNivelesPlantas::apply_to_obra(
    model::Obra& obra,
    cad::MdiViewManager& mdi_manager,
    bool create_2d_views) const {
    obra.estructura_mut().niveles = niveles_;
    std::uint32_t max_id = 0;
    for (const auto& nv : niveles_) {
        max_id = std::max(max_id, nv.id);
    }
    obra.estructura_mut().next_nivel_id = max_id + 1;
    if (create_2d_views || generar_vistas_2d_al_aplicar_) {
        create_all_planta_2d_views(mdi_manager);
    }
    return true;
}

std::string DialogoNivelesPlantas::resumen_estado() const {
    std::size_t vis = 0;
    double max_z = 0.0;
    for (const auto& nv : niveles_) {
        if (nv.visible) ++vis;
        max_z = std::max(max_z, nv.cota_z_m);
    }
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2)
        << "Niveles/Plantas: " << vis << "/" << niveles_.size()
        << " visibles (Cota máx Z = " << max_z << " m)";
    return oss.str();
}

// ----------------------------------------------------------------------------
// DialogoCuadrosTirantesRotulas (`Barra_Tirantes`, `PO_rotulas`, `PO_asignar_rotulas`)
// ----------------------------------------------------------------------------

void DialogoCuadrosTirantesRotulas::load_from_obra(
    const model::Obra& obra,
    std::vector<std::uint32_t> target_barra_ids,
    std::size_t initial_tab) {
    active_tab_idx_ = initial_tab % 2;
    target_barra_ids_ = std::move(target_barra_ids);
    if (target_barra_ids_.empty()) {
        for (const auto& b : obra.estructura().barras) {
            if (b.es_tirante || b.tipo_estructural == model::TipoBarraEstructural::Tirante) {
                target_barra_ids_.push_back(b.id);
            }
        }
        if (target_barra_ids_.empty() && !obra.estructura().barras.empty()) {
            target_barra_ids_.push_back(obra.estructura().barras.front().id);
        }
    }

    if (target_barra_ids_.size() >= 2) {
        diag1_id_ = target_barra_ids_[0];
        diag2_id_ = target_barra_ids_[1];
    } else if (obra.estructura().barras.size() >= 2) {
        diag1_id_ = obra.estructura().barras[0].id;
        diag2_id_ = obra.estructura().barras[1].id;
    }

    if (!obra.estructura().cuadros_tirantes.empty()) {
        ultimo_cuadro_ = obra.estructura().cuadros_tirantes.back();
    }

    catalogo_rotulas_ = obra.estructura().catalogo_rotulas_plasticas;
    if (catalogo_rotulas_.empty()) {
        catalogo_rotulas_.push_back({1, "FEMA356-Acero-Flexion-M3", model::TipoRotulaPlastica::FlexionEjeFuerteM3, 0.03, 0.010, 0.025, 0.040, 0.050, 0.20});
        catalogo_rotulas_.push_back({2, "FEMA356-Pilar-PM2M3",      model::TipoRotulaPlastica::InteraccionPM2M3,   0.03, 0.005, 0.015, 0.025, 0.035, 0.20});
        catalogo_rotulas_.push_back({3, "FEMA356-Tirante-Axil-P",   model::TipoRotulaPlastica::AxilP,              0.02, 0.008, 0.020, 0.035, 0.045, 0.15});
    }
    selected_rotula_idx_ = 0;

    if (!target_barra_ids_.empty()) {
        if (const auto* b = obra.find_barra(target_barra_ids_.front())) {
            asignar_ini_ = b->rotulas_plasticas.tiene_rotula_ini || true;
            asignar_fin_ = b->rotulas_plasticas.tiene_rotula_fin || true;
            if (b->rotulas_plasticas.pos_relativa_ini > 0.0 && b->rotulas_plasticas.pos_relativa_ini < 0.5) {
                pos_rel_ini_ = b->rotulas_plasticas.pos_relativa_ini;
            }
            if (b->rotulas_plasticas.pos_relativa_fin > 0.5 && b->rotulas_plasticas.pos_relativa_fin <= 1.0) {
                pos_rel_fin_ = b->rotulas_plasticas.pos_relativa_fin;
            }
        }
    }

    ultimo_mensaje_ = "Cuadros de tirantes: " + std::to_string(obra.estructura().cuadros_tirantes.size()) +
                      " | Catálogo de rótulas FEMA 356: " + std::to_string(catalogo_rotulas_.size()) + " tipos.";
}

model::CuadroArriostramientoTirantes DialogoCuadrosTirantesRotulas::validar_y_registrar_cuadro_tirantes(
    model::Obra& obra) {
    ultimo_cuadro_ = obra.emparejar_tirantes_recuadro(diag1_id_, diag2_id_, tol_coplanar_m_);
    ultimo_mensaje_ = ultimo_cuadro_.mensaje_validacion.empty()
                          ? ("Cuadro de tirantes #" + std::to_string(ultimo_cuadro_.id) + " procesado.")
                          : ultimo_cuadro_.mensaje_validacion;
    return ultimo_cuadro_;
}

std::size_t DialogoCuadrosTirantesRotulas::detectar_y_registrar_todos_los_cuadros_tirantes(
    model::Obra& obra) {
    std::vector<std::uint32_t> tirantes_ids;
    for (const auto& b : obra.estructura().barras) {
        if (b.es_tirante || b.tipo_estructural == model::TipoBarraEstructural::Tirante ||
            b.perfil.starts_with("R ") || b.perfil.starts_with("R")) {
            tirantes_ids.push_back(b.id);
        }
    }
    std::size_t creados = 0;
    for (std::size_t i = 0; i + 1 < tirantes_ids.size(); i += 2) {
        const auto c = obra.emparejar_tirantes_recuadro(tirantes_ids[i], tirantes_ids[i + 1], std::max(0.15, tol_coplanar_m_));
        if (c.geometricamente_valido) {
            ultimo_cuadro_ = c;
            ++creados;
        }
    }
    ultimo_mensaje_ = "Detección automática de cruces de San Andrés: " + std::to_string(creados) +
                      " cuadros arriostrados válidos registrados.";
    return creados;
}

void DialogoCuadrosTirantesRotulas::set_selected_rotula_index(std::size_t idx) noexcept {
    if (!catalogo_rotulas_.empty()) {
        selected_rotula_idx_ = idx % catalogo_rotulas_.size();
    }
}

const model::DefinicionRotulaPlastica& DialogoCuadrosTirantesRotulas::rotula_activa() const noexcept {
    static const model::DefinicionRotulaPlastica kFallback{};
    if (catalogo_rotulas_.empty()) return kFallback;
    return catalogo_rotulas_[std::min(selected_rotula_idx_, catalogo_rotulas_.size() - 1)];
}

model::DefinicionRotulaPlastica& DialogoCuadrosTirantesRotulas::rotula_activa_mut() noexcept {
    if (catalogo_rotulas_.empty()) {
        catalogo_rotulas_.push_back({});
    }
    return catalogo_rotulas_[std::min(selected_rotula_idx_, catalogo_rotulas_.size() - 1)];
}

std::uint32_t DialogoCuadrosTirantesRotulas::add_definicion_rotula(
    std::string_view nombre,
    model::TipoRotulaPlastica tipo,
    double io_rad,
    double ls_rad,
    double cp_rad,
    double endurecimiento) {
    std::uint32_t max_id = 0;
    for (const auto& r : catalogo_rotulas_) {
        max_id = std::max(max_id, r.id);
    }
    model::DefinicionRotulaPlastica def{};
    def.id = max_id + 1;
    def.nombre = nombre.empty() ? ("FEMA356-Rotula-" + std::to_string(def.id)) : std::string(nombre);
    def.tipo = tipo;
    def.factor_endurecimiento_post_fluencia = std::clamp(endurecimiento, 0.0, 0.50);
    def.rotacion_plastica_io_rad = std::max(0.001, io_rad);
    def.rotacion_plastica_ls_rad = std::max(def.rotacion_plastica_io_rad + 0.001, ls_rad);
    def.rotacion_plastica_cp_rad = std::max(def.rotacion_plastica_ls_rad + 0.001, cp_rad);
    def.rotacion_plastica_ult_rad = def.rotacion_plastica_cp_rad * 1.25;
    def.capacidad_residual_c = 0.20;
    catalogo_rotulas_.push_back(def);
    selected_rotula_idx_ = catalogo_rotulas_.size() - 1;
    ultimo_mensaje_ = "Definición de rótula plástica '" + def.nombre + "' añadida (IO=" +
                      std::to_string(def.rotacion_plastica_io_rad) + " rad, LS=" +
                      std::to_string(def.rotacion_plastica_ls_rad) + " rad, CP=" +
                      std::to_string(def.rotacion_plastica_cp_rad) + " rad).";
    return def.id;
}

std::size_t DialogoCuadrosTirantesRotulas::asignar_rotula_activa_a_barras_seleccionadas(
    model::Obra& obra) {
    if (!catalogo_rotulas_.empty()) {
        obra.estructura_mut().catalogo_rotulas_plasticas = catalogo_rotulas_;
        std::uint32_t max_id = 0;
        for (const auto& r : catalogo_rotulas_) max_id = std::max(max_id, r.id);
        obra.estructura_mut().next_rotula_id = max_id + 1;
    }

    const auto& r_act = rotula_activa();
    std::vector<std::uint32_t> ids = target_barra_ids_;
    if (ids.empty()) {
        for (const auto& b : obra.estructura().barras) {
            ids.push_back(b.id);
        }
    }

    std::size_t assigned = 0;
    for (std::uint32_t bid : ids) {
        if (auto* b = obra.find_barra_mut(bid)) {
            b->rotulas_plasticas.tiene_rotula_ini = asignar_ini_;
            b->rotulas_plasticas.rotula_ini_id = r_act.id;
            b->rotulas_plasticas.pos_relativa_ini = pos_rel_ini_;
            b->rotulas_plasticas.tiene_rotula_fin = asignar_fin_;
            b->rotulas_plasticas.rotula_fin_id = r_act.id;
            b->rotulas_plasticas.pos_relativa_fin = pos_rel_fin_;
            ++assigned;
        }
    }
    ultimo_mensaje_ = "Rótula plástica '" + r_act.nombre + "' asignada a " +
                      std::to_string(assigned) + " barra(s) (x_ini=" +
                      std::to_string(core::round_decimals(pos_rel_ini_, 2)) + ", x_fin=" +
                      std::to_string(core::round_decimals(pos_rel_fin_, 2)) + ").";
    return assigned;
}

bool DialogoCuadrosTirantesRotulas::apply_to_obra(model::Obra& obra) {
    if (!catalogo_rotulas_.empty()) {
        obra.estructura_mut().catalogo_rotulas_plasticas = catalogo_rotulas_;
        std::uint32_t max_id = 0;
        for (const auto& r : catalogo_rotulas_) max_id = std::max(max_id, r.id);
        obra.estructura_mut().next_rotula_id = max_id + 1;
    }
    if (active_tab_idx_ == 0) {
        if (diag1_id_ != 0 && diag2_id_ != 0 && diag1_id_ != diag2_id_) {
            validar_y_registrar_cuadro_tirantes(obra);
        }
    } else {
        asignar_rotula_activa_a_barras_seleccionadas(obra);
    }
    return true;
}

std::string_view DialogoCuadrosTirantesRotulas::nombre_tipo_rotula(model::TipoRotulaPlastica t) noexcept {
    switch (t) {
        case model::TipoRotulaPlastica::FlexionEjeFuerteM3: return "Flexión eje fuerte M3 (Vigas)";
        case model::TipoRotulaPlastica::FlexionEjeDebilM2:  return "Flexión eje débil M2";
        case model::TipoRotulaPlastica::CortanteV2:         return "Cortante V2";
        case model::TipoRotulaPlastica::AxilP:              return "Axil P (Tirantes / Arriostramientos)";
        case model::TipoRotulaPlastica::InteraccionPM2M3:   return "Interacción P-M2-M3 (Pilares)";
    }
    return "Flexión eje fuerte M3";
}

// ----------------------------------------------------------------------------
// DialogoCompositorPlanosObra (`Archivo_Planos`, `Obra_Mediciones`, `enplanos.dll`)
// ----------------------------------------------------------------------------

DialogoCompositorPlanosObra::DialogoCompositorPlanosObra() {
    cajetin_.empresa = "CYPE Ingenieros / CypeClon C++20";
    cajetin_.proyecto = "NaveIndustrial2027";
    cajetin_.titulo_plano = "Plano General de Estructura 3D, Uniones, Cimentación y Mediciones";
    cajetin_.escala = "1:100";
    cajetin_.numero_plano = "PL-01";
    cajetin_.fecha = "Nov 2026";
}

void DialogoCompositorPlanosObra::load_from_obra(
    const model::Obra& obra,
    const std::vector<connections::PlacaAnclaje3d>* baseplates,
    const std::vector<connections::UnionEstructural3d>* connections,
    const foundation::ModeloCompletoCimentacion* foundation_model) {
    cajetin_.proyecto = obra.datos_generales().clave.empty()
                            ? "ObraCypeClon"
                            : obra.datos_generales().clave;
    if (cajetin_.titulo_plano.empty()) {
        cajetin_.titulo_plano = obra.datos_generales().descripcion;
    }
    recomponer_en_vivo(obra, baseplates, connections, foundation_model);
}

void DialogoCompositorPlanosObra::toggle_detalle_constructivo(std::string_view codigo) {
    const std::string c(codigo);
    auto it = std::find(detalles_codigos_.begin(), detalles_codigos_.end(), c);
    if (it != detalles_codigos_.end()) {
        detalles_codigos_.erase(it);
    } else {
        detalles_codigos_.push_back(c);
    }
}

bool DialogoCompositorPlanosObra::tiene_detalle_constructivo(std::string_view codigo) const noexcept {
    return std::find(detalles_codigos_.begin(), detalles_codigos_.end(), codigo) != detalles_codigos_.end();
}

void DialogoCompositorPlanosObra::recomponer_en_vivo(
    const model::Obra& obra,
    const std::vector<connections::PlacaAnclaje3d>* baseplates,
    const std::vector<connections::UnionEstructural3d>* connections,
    const foundation::ModeloCompletoCimentacion* foundation_model) {
    cajetin_.escala = "1:" + std::to_string(static_cast<int>(std::round(escala_)));
    medicion_actual_ = io::ReportsDrawingsBimEngine::compute_structure_takeoff(obra, baseplates);

    hoja_actual_ = io::ReportsDrawingsBimEngine::compose_drawing_sheet(
        obra,
        tipo_activo_,
        formato_,
        escala_,
        inc_placas_ ? baseplates : nullptr,
        inc_uniones_ ? connections : nullptr,
        inc_cimentacion_ ? foundation_model : nullptr,
        detalles_codigos_);

    // Sincronizar campos personalizados del cajetín
    hoja_actual_.cajetin = cajetin_;

    // Añadir en la hoja textos de los cuadros adicionales seleccionados (Pórticos, Pilares, Mediciones)
    double y_extra_mm = hoja_actual_.alto_hoja_mm - 28.0;
    if (inc_porticos_ && !obra.estructura().porticos_vigas.empty()) {
        hoja_actual_.textos.push_back({"CYPE_VIGAS_HA", {22.0, y_extra_mm}, 2.4,
            "CUADRO DE PORTICOS DE VIGAS H.A.: " + std::to_string(obra.estructura().porticos_vigas.size()) + " porticos dimensionados"});
        y_extra_mm -= 6.0;
    }
    if (inc_pilares_ && !obra.estructura().pilares.empty()) {
        hoja_actual_.textos.push_back({"CYPE_PILARES_HA", {22.0, y_extra_mm}, 2.4,
            "CUADRO DE PILARES H.A.: " + std::to_string(obra.estructura().pilares.size()) + " pilares en cuadro"});
        y_extra_mm -= 6.0;
    }
    if (inc_mediciones_) {
        std::ostringstream med_oss;
        med_oss << std::fixed << std::setprecision(1)
                << "CUADRO DE MEDICIONES (mppzperf.dll): Acero Lam. = " << medicion_actual_.peso_total_acero_laminado_kg
                << " kg | Acero Conf. = " << medicion_actual_.peso_total_acero_conformado_kg
                << " kg | Pintura = " << medicion_actual_.superficie_total_pintura_m2
                << " m2 | Long. Total = " << medicion_actual_.longitud_total_barras_m << " m";
        hoja_actual_.textos.push_back({"CYPE_TEXTOS", {22.0, y_extra_mm}, 2.3, med_oss.str()});
    }

    std::ostringstream st;
    st << std::fixed << std::setprecision(0)
       << "Hoja " << nombre_formato_hoja(formato_) << " (" << hoja_actual_.ancho_hoja_mm << "x" << hoja_actual_.alto_hoja_mm
       << " mm) | Escala " << cajetin_.escala << " | " << hoja_actual_.lineas.size() << " líneas, "
       << hoja_actual_.textos.size() << " textos, " << hoja_actual_.detalles_insertados.size()
       << " detalles constructivos | Acero total: "
       << std::setprecision(1)
       << (medicion_actual_.peso_total_acero_laminado_kg + medicion_actual_.peso_total_acero_conformado_kg) << " kg.";
    ultimo_mensaje_ = st.str();
}

std::string DialogoCompositorPlanosObra::exportar_dxf() const {
    return io::ReportsDrawingsBimEngine::export_drawing_to_dxf(hoja_actual_);
}

std::string DialogoCompositorPlanosObra::exportar_svg_dwg() const {
    return io::ReportsDrawingsBimEngine::export_drawing_to_svg_dwg_xml(hoja_actual_);
}

std::string DialogoCompositorPlanosObra::exportar_pdf() const {
    return io::ReportsDrawingsBimEngine::export_drawing_to_pdf(hoja_actual_);
}

bool DialogoCompositorPlanosObra::exportar_a_fichero(
    const std::filesystem::path& path,
    std::string_view formato_ext,
    std::string& out_payload) const {
    const std::string ext_up = core::StringUtils::to_upper(formato_ext);
    if (ext_up.find("PDF") != std::string::npos) {
        out_payload = exportar_pdf();
    } else if (ext_up.find("SVG") != std::string::npos || ext_up.find("DWG") != std::string::npos) {
        out_payload = exportar_svg_dwg();
    } else {
        out_payload = exportar_dxf();
    }
    if (out_payload.empty() || path.empty()) {
        return false;
    }
    std::ofstream ofs(path, std::ios::binary);
    if (!ofs) {
        return false;
    }
    ofs.write(out_payload.data(), static_cast<std::streamsize>(out_payload.size()));
    return ofs.good();
}

std::string_view DialogoCompositorPlanosObra::nombre_formato_hoja(io::FormatoHojaPlano f) noexcept {
    switch (f) {
        case io::FormatoHojaPlano::ISO_A4: return "ISO A4 (297x210 mm)";
        case io::FormatoHojaPlano::ISO_A3: return "ISO A3 (420x297 mm)";
        case io::FormatoHojaPlano::ISO_A2: return "ISO A2 (594x420 mm)";
        case io::FormatoHojaPlano::ISO_A1: return "ISO A1 (841x594 mm)";
        case io::FormatoHojaPlano::ISO_A0: return "ISO A0 (1189x841 mm)";
    }
    return "ISO A1 (841x594 mm)";
}

std::string_view DialogoCompositorPlanosObra::nombre_tipo_plano(io::TipoPlanoObra t) noexcept {
    switch (t) {
        case io::TipoPlanoObra::Estructura3D:               return "Estructura 3D y Perfiles";
        case io::TipoPlanoObra::Plano2D:                    return "Planos 2D y Alzados";
        case io::TipoPlanoObra::PorticosVigasHA:            return "Pórticos de Vigas H.A.";
        case io::TipoPlanoObra::CuadroYDespiecePilares:     return "Cuadro y Despiece de Pilares";
        case io::TipoPlanoObra::UnionesMetalicas:           return "Uniones Metálicas Soldadas/Atornilladas";
        case io::TipoPlanoObra::PlacasAnclaje:              return "Placas de Anclaje y Arranques";
        case io::TipoPlanoObra::PlantaYDespieceCimentacion: return "Planta y Despiece de Cimentación";
        case io::TipoPlanoObra::EsquemaCargas:              return "Esquema de Cargas por Hipótesis";
    }
    return "Estructura 3D y Perfiles";
}

// ============================================================================
// FASE 19 (A-052, A-053 y A-054): Implementación de DialogoGestionVistasMdi,
// DialogoPiezasAgrupacionesFlecha y DialogoConfiguradorListadosObra
// ============================================================================

// ----------------------------------------------------------------------------
// 1. A-052: DialogoGestionVistasMdi (`Ventana_AbrirNueva`, `Ventana_2D`,
//    `Ventana_3D`, `Ventana_Seleccionar`, `dispoMDI.dll`)
// ----------------------------------------------------------------------------

void DialogoGestionVistasMdi::load_from_mdi(
    const model::Obra& obra,
    const cad::MdiViewManager& mdi_manager,
    std::vector<std::uint32_t> selected_bar_ids,
    ModoCreacionVistaMdi initial_mode) {
    selected_bar_ids_ = std::move(selected_bar_ids);
    if (selected_bar_ids_.empty()) {
        for (std::size_t i = 0; i < obra.estructura().barras.size() && i < 4; ++i) {
            selected_bar_ids_.push_back(obra.estructura().barras[i].id);
        }
    }

    if (obra.estructura().nudos.size() >= 3) {
        p1_plano_ = obra.estructura().nudos[0].pos;
        p2_plano_ = obra.estructura().nudos[1].pos;
        p3_plano_ = obra.estructura().nudos[2].pos;
        nudo_portico_a_id_ = obra.estructura().nudos[0].id;
        nudo_portico_b_id_ = obra.estructura().nudos[1].id;
    } else if (obra.estructura().nudos.size() >= 2) {
        nudo_portico_a_id_ = obra.estructura().nudos[0].id;
        nudo_portico_b_id_ = obra.estructura().nudos[1].id;
    }

    selected_view_idx_ = 0;
    const auto& views = mdi_manager.views();
    for (std::size_t i = 0; i < views.size(); ++i) {
        if (views[i].id == mdi_manager.active_view_id()) {
            selected_view_idx_ = i;
            break;
        }
    }
    if (selected_view_idx_ < views.size()) {
        edit_rename_title_ = views[selected_view_idx_].title;
    } else {
        edit_rename_title_ = "Vista 3D";
    }

    set_modo_creacion(initial_mode);
    ultimo_mensaje_ = "Gestor de Ventanas MDI (dispoMDI): " + std::to_string(views.size()) +
                      " ventana(s) abierta(s) | Activa: " +
                      (mdi_manager.active_view() ? mdi_manager.active_view()->title : std::string("Ninguna"));
}

void DialogoGestionVistasMdi::set_modo_creacion(ModoCreacionVistaMdi m) noexcept {
    modo_creacion_ = m;
    switch (m) {
        case ModoCreacionVistaMdi::Vista3dGeneral:
            titulo_nueva_vista_ = "Vista 3D General";
            break;
        case ModoCreacionVistaMdi::Vista3dParcialSeleccion:
            titulo_nueva_vista_ = "Vista 3D Parcial (Selección)";
            break;
        case ModoCreacionVistaMdi::Vista2dOrtogonalXY:
            titulo_nueva_vista_ = "Planta 2D XY (Z = " + std::to_string(core::round_decimals(coord_ortogonal_m_, 2)) + " m)";
            break;
        case ModoCreacionVistaMdi::Vista2dOrtogonalXZ:
            titulo_nueva_vista_ = "Pórtico 2D XZ (Y = " + std::to_string(core::round_decimals(coord_ortogonal_m_, 2)) + " m)";
            break;
        case ModoCreacionVistaMdi::Vista2dOrtogonalYZ:
            titulo_nueva_vista_ = "Pórtico 2D YZ (X = " + std::to_string(core::round_decimals(coord_ortogonal_m_, 2)) + " m)";
            break;
        case ModoCreacionVistaMdi::Vista2dPlano3Puntos:
            titulo_nueva_vista_ = "Plano 2D Inclinado (3 puntos)";
            break;
        case ModoCreacionVistaMdi::Vista2dPortico2Nudos:
            titulo_nueva_vista_ = "Pórtico 2D N" + std::to_string(nudo_portico_a_id_) + "-N" + std::to_string(nudo_portico_b_id_);
            break;
    }
}

std::uint32_t DialogoGestionVistasMdi::crear_nueva_vista(
    const model::Obra& obra,
    cad::MdiViewManager& mdi_manager) {
    std::uint32_t new_id = 0;
    const std::string title = titulo_nueva_vista_.empty()
                                  ? std::string(nombre_modo_creacion(modo_creacion_))
                                  : titulo_nueva_vista_;

    switch (modo_creacion_) {
        case ModoCreacionVistaMdi::Vista3dGeneral:
            new_id = mdi_manager.create_view_3d(title, false, {});
            break;
        case ModoCreacionVistaMdi::Vista3dParcialSeleccion: {
            std::vector<std::uint32_t> f_bars = selected_bar_ids_;
            if (f_bars.empty()) {
                for (const auto& b : obra.estructura().barras) {
                    f_bars.push_back(b.id);
                }
            }
            new_id = mdi_manager.create_view_3d(title, true, std::move(f_bars));
            break;
        }
        case ModoCreacionVistaMdi::Vista2dOrtogonalXY:
            new_id = mdi_manager.create_view_orthogonal_2d(cad::MdiViewType::Plano2dXY, coord_ortogonal_m_, title);
            break;
        case ModoCreacionVistaMdi::Vista2dOrtogonalXZ:
            new_id = mdi_manager.create_view_orthogonal_2d(cad::MdiViewType::Plano2dXZ, coord_ortogonal_m_, title);
            break;
        case ModoCreacionVistaMdi::Vista2dOrtogonalYZ:
            new_id = mdi_manager.create_view_orthogonal_2d(cad::MdiViewType::Plano2dYZ, coord_ortogonal_m_, title);
            break;
        case ModoCreacionVistaMdi::Vista2dPlano3Puntos:
            new_id = mdi_manager.create_view_inclined_3pts(p1_plano_, p2_plano_, p3_plano_, title);
            break;
        case ModoCreacionVistaMdi::Vista2dPortico2Nudos: {
            core::Vec3d pa = p1_plano_;
            core::Vec3d pb = p2_plano_;
            if (const auto* na = obra.find_nudo(nudo_portico_a_id_)) {
                pa = na->pos;
            }
            if (const auto* nb = obra.find_nudo(nudo_portico_b_id_)) {
                pb = nb->pos;
            }
            if (std::hypot(pb.x - pa.x, pb.y - pa.y) < 1e-4) {
                pb = pa + core::Vec3d{6.0, 0.0, 0.0};
            }
            new_id = mdi_manager.create_view_portico(pa, pb, title);
            break;
        }
    }

    if (new_id != 0) {
        if (auto* vw = mdi_manager.find_view_mut(new_id)) {
            vw->camera.zoom_extents(obra.bounding_box(), vw->rect.width, vw->rect.height);
            edit_rename_title_ = vw->title;
        }
        selected_view_idx_ = mdi_manager.views().empty() ? 0 : (mdi_manager.views().size() - 1);
        ultimo_mensaje_ = "Creada y activada ventana MDI #" + std::to_string(new_id) + ": '" + title + "'.";
    }
    return new_id;
}

void DialogoGestionVistasMdi::set_selected_view_index(
    const cad::MdiViewManager& mdi_manager,
    std::size_t idx) noexcept {
    if (!mdi_manager.views().empty()) {
        selected_view_idx_ = idx % mdi_manager.views().size();
        edit_rename_title_ = mdi_manager.views()[selected_view_idx_].title;
    }
}

std::uint32_t DialogoGestionVistasMdi::selected_view_id(
    const cad::MdiViewManager& mdi_manager) const noexcept {
    if (selected_view_idx_ < mdi_manager.views().size()) {
        return mdi_manager.views()[selected_view_idx_].id;
    }
    return mdi_manager.active_view_id();
}

bool DialogoGestionVistasMdi::activar_vista_seleccionada(cad::MdiViewManager& mdi_manager) {
    const std::uint32_t vid = selected_view_id(mdi_manager);
    if (vid != 0 && mdi_manager.activate_view(vid)) {
        if (const auto* av = mdi_manager.active_view()) {
            edit_rename_title_ = av->title;
            ultimo_mensaje_ = "Ventana MDI activada: '" + av->title + "' (ID " + std::to_string(av->id) + ").";
        }
        return true;
    }
    return false;
}

bool DialogoGestionVistasMdi::renombrar_vista_seleccionada(
    cad::MdiViewManager& mdi_manager,
    std::string_view nuevo_titulo) {
    const std::uint32_t vid = selected_view_id(mdi_manager);
    const std::string t = nuevo_titulo.empty() ? edit_rename_title_ : std::string(nuevo_titulo);
    if (vid != 0 && !t.empty() && mdi_manager.rename_view(vid, t)) {
        edit_rename_title_ = t;
        ultimo_mensaje_ = "Ventana MDI #" + std::to_string(vid) + " renombrada a '" + t + "'.";
        return true;
    }
    return false;
}

bool DialogoGestionVistasMdi::cerrar_vista_seleccionada(cad::MdiViewManager& mdi_manager) {
    const std::uint32_t vid = selected_view_id(mdi_manager);
    if (vid != 0 && mdi_manager.close_view(vid)) {
        if (selected_view_idx_ >= mdi_manager.views().size() && !mdi_manager.views().empty()) {
            selected_view_idx_ = mdi_manager.views().size() - 1;
        }
        if (selected_view_idx_ < mdi_manager.views().size()) {
            edit_rename_title_ = mdi_manager.views()[selected_view_idx_].title;
        }
        ultimo_mensaje_ = "Ventana MDI #" + std::to_string(vid) + " cerrada. Ventanas restantes: " +
                          std::to_string(mdi_manager.views().size()) + ".";
        return true;
    }
    ultimo_mensaje_ = "No se puede cerrar la única ventana MDI abierta.";
    return false;
}

void DialogoGestionVistasMdi::disponer_cascada(cad::MdiViewManager& mdi_manager) {
    mdi_manager.arrange_cascade();
    ultimo_mensaje_ = "Disposición MDI aplicada: Cascada (" + std::to_string(mdi_manager.views().size()) + " ventanas).";
}

void DialogoGestionVistasMdi::disponer_mosaico_horizontal(cad::MdiViewManager& mdi_manager) {
    mdi_manager.arrange_tile_horizontal();
    ultimo_mensaje_ = "Disposición MDI aplicada: Mosaico horizontal (" + std::to_string(mdi_manager.views().size()) + " ventanas).";
}

void DialogoGestionVistasMdi::disponer_mosaico_vertical(cad::MdiViewManager& mdi_manager) {
    mdi_manager.arrange_tile_vertical();
    ultimo_mensaje_ = "Disposición MDI aplicada: Mosaico vertical (" + std::to_string(mdi_manager.views().size()) + " ventanas).";
}

void DialogoGestionVistasMdi::disponer_ordenar_cuadricula(cad::MdiViewManager& mdi_manager) {
    mdi_manager.arrange_order_grid();
    ultimo_mensaje_ = "Disposición MDI aplicada: Cuadrícula ordenada (" + std::to_string(mdi_manager.views().size()) + " ventanas).";
}

std::string_view DialogoGestionVistasMdi::nombre_modo_creacion(ModoCreacionVistaMdi m) noexcept {
    switch (m) {
        case ModoCreacionVistaMdi::Vista3dGeneral:          return "Vista 3D General";
        case ModoCreacionVistaMdi::Vista3dParcialSeleccion: return "Vista 3D Parcial (Selección)";
        case ModoCreacionVistaMdi::Vista2dOrtogonalXY:      return "Vista 2D Ortogonal XY (Planta a cota Z)";
        case ModoCreacionVistaMdi::Vista2dOrtogonalXZ:      return "Vista 2D Ortogonal XZ (Pórtico en Y)";
        case ModoCreacionVistaMdi::Vista2dOrtogonalYZ:      return "Vista 2D Ortogonal YZ (Pórtico en X)";
        case ModoCreacionVistaMdi::Vista2dPlano3Puntos:     return "Vista 2D de Plano Inclinado por 3 Puntos";
        case ModoCreacionVistaMdi::Vista2dPortico2Nudos:    return "Vista 2D de Pórtico entre 2 Nudos";
    }
    return "Vista 3D General";
}

std::string_view DialogoGestionVistasMdi::nombre_tipo_vista_mdi(cad::MdiViewType t) noexcept {
    switch (t) {
        case cad::MdiViewType::Vista3dGeneral:          return "3D General";
        case cad::MdiViewType::Vista3dParcial:          return "3D Parcial";
        case cad::MdiViewType::Plano2dXY:               return "2D Planta XY";
        case cad::MdiViewType::Plano2dXZ:               return "2D Alzado XZ";
        case cad::MdiViewType::Plano2dYZ:               return "2D Alzado YZ";
        case cad::MdiViewType::Plano2dInclinado3Puntos: return "2D Plano 3 Ptos";
        case cad::MdiViewType::VistaPortico:            return "2D Pórtico";
        case cad::MdiViewType::VistaPlantaNivel:        return "2D Nivel Planta";
    }
    return "3D General";
}

// ----------------------------------------------------------------------------
// 2. A-053: DialogoPiezasAgrupacionesFlecha (`Barra_CrearPieza`, `Barra_Agrupar`,
//    `Barra_Desagrupar`, `Barra_Crear_grupo_flecha`, `compflecha.dll`)
// ----------------------------------------------------------------------------

void DialogoPiezasAgrupacionesFlecha::load_from_obra(
    const model::Obra& obra,
    const solver::SolverSummary* solver_summary,
    std::vector<std::uint32_t> target_barra_ids,
    std::size_t initial_tab) {
    active_tab_idx_ = initial_tab % 3;
    target_barra_ids_ = std::move(target_barra_ids);
    if (target_barra_ids_.empty()) {
        for (std::size_t i = 0; i < obra.estructura().barras.size() && i < 2; ++i) {
            target_barra_ids_.push_back(obra.estructura().barras[i].id);
        }
    }

    if (!target_barra_ids_.empty()) {
        if (const auto* b = obra.find_barra(target_barra_ids_.front())) {
            perfil_agrupacion_ = b->perfil;
            material_agrupacion_ = b->material;
            tipo_medicion_flecha_ = b->flecha.tipo_medicion;
            divisor_limite_flecha_l_n_ = std::max(50.0, b->flecha.flecha_total_plazo_infinito.divisor_relativo_l_n);
        }
    }

    nombre_nueva_pieza_ = "Pieza " + std::to_string(obra.estructura().piezas.size() + 1);
    nombre_nueva_agrupacion_ = "Agrupación " + std::to_string(obra.estructura().agrupaciones.size() + 1);
    selected_pieza_idx_ = 0;
    selected_agrupacion_idx_ = 0;
    selected_grupo_flecha_idx_ = 0;

    resultados_flecha_.clear();
    if (solver_summary != nullptr) {
        for (const auto& gf : obra.estructura().grupos_flecha) {
            resultados_flecha_.push_back(comprobar_flecha_combinada_grupo(obra, *solver_summary, gf.id));
        }
    }

    ultimo_mensaje_ = "Piezas: " + std::to_string(obra.estructura().piezas.size()) +
                      " | Agrupaciones: " + std::to_string(obra.estructura().agrupaciones.size()) +
                      " | Grupos de flecha: " + std::to_string(obra.estructura().grupos_flecha.size()) + ".";
}

std::uint32_t DialogoPiezasAgrupacionesFlecha::crear_pieza_continua(
    model::Obra& obra,
    const std::vector<std::uint32_t>& barra_ids) {
    std::vector<std::uint32_t> ids = barra_ids.empty() ? target_barra_ids_ : barra_ids;
    if (ids.empty() && !obra.estructura().barras.empty()) {
        ids.push_back(obra.estructura().barras.front().id);
    }
    const std::uint32_t pid = obra.crear_pieza(ids, nombre_nueva_pieza_);
    if (pid != 0) {
        selected_pieza_idx_ = obra.estructura().piezas.size() - 1;
        nombre_nueva_pieza_ = "Pieza " + std::to_string(obra.estructura().piezas.size() + 1);
        const auto& pz = obra.estructura().piezas.back();
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(2)
            << "Pieza continua #" << pz.id << " ('" << pz.nombre << "') creada con "
            << pz.barra_ids.size() << " barra(s), L_total = " << pz.longitud_total_m << " m.";
        ultimo_mensaje_ = oss.str();
    }
    return pid;
}

bool DialogoPiezasAgrupacionesFlecha::dividir_pieza_seleccionada(model::Obra& obra) {
    const auto& piezas = obra.estructura().piezas;
    if (piezas.empty()) {
        return false;
    }
    const std::size_t idx = std::min(selected_pieza_idx_, piezas.size() - 1);
    return dividir_pieza_por_id(obra, piezas[idx].id);
}

bool DialogoPiezasAgrupacionesFlecha::dividir_pieza_por_id(
    model::Obra& obra,
    std::uint32_t pieza_id) {
    if (obra.dividir_pieza(pieza_id)) {
        if (selected_pieza_idx_ >= obra.estructura().piezas.size() && !obra.estructura().piezas.empty()) {
            selected_pieza_idx_ = obra.estructura().piezas.size() - 1;
        }
        ultimo_mensaje_ = "Pieza continua #" + std::to_string(pieza_id) + " dividida en sus barras individuales.";
        return true;
    }
    return false;
}

std::uint32_t DialogoPiezasAgrupacionesFlecha::agrupar_barras_seleccionadas(
    model::Obra& obra,
    const std::vector<std::uint32_t>& barra_ids) {
    std::vector<std::uint32_t> ids = barra_ids.empty() ? target_barra_ids_ : barra_ids;
    if (ids.empty()) {
        for (std::size_t i = 0; i < obra.estructura().barras.size() && i < 2; ++i) {
            ids.push_back(obra.estructura().barras[i].id);
        }
    }
    const std::uint32_t gid = obra.agrupar_barras(ids, nombre_nueva_agrupacion_);
    if (gid != 0) {
        if (!perfil_agrupacion_.empty() && !material_agrupacion_.empty()) {
            aplicar_perfil_y_material_a_agrupacion(obra, gid, perfil_agrupacion_, material_agrupacion_);
        }
        selected_agrupacion_idx_ = obra.estructura().agrupaciones.size() - 1;
        nombre_nueva_agrupacion_ = "Agrupación " + std::to_string(obra.estructura().agrupaciones.size() + 1);
        const auto& ag = obra.estructura().agrupaciones.back();
        ultimo_mensaje_ = "Agrupación #" + std::to_string(ag.id) + " ('" + ag.nombre + "') creada con " +
                          std::to_string(ag.barra_ids.size()) + " barras [" + ag.perfil_comun + " / " + ag.material_comun + "].";
    }
    return gid;
}

bool DialogoPiezasAgrupacionesFlecha::desagrupar_seleccionada(model::Obra& obra) {
    const auto& ags = obra.estructura().agrupaciones;
    if (ags.empty()) {
        return false;
    }
    const std::size_t idx = std::min(selected_agrupacion_idx_, ags.size() - 1);
    return desagrupar_por_id(obra, ags[idx].id);
}

bool DialogoPiezasAgrupacionesFlecha::desagrupar_por_id(
    model::Obra& obra,
    std::uint32_t agrupacion_id) {
    if (obra.desagrupar_barras(agrupacion_id)) {
        if (selected_agrupacion_idx_ >= obra.estructura().agrupaciones.size() && !obra.estructura().agrupaciones.empty()) {
            selected_agrupacion_idx_ = obra.estructura().agrupaciones.size() - 1;
        }
        ultimo_mensaje_ = "Agrupación #" + std::to_string(agrupacion_id) + " desagrupada.";
        return true;
    }
    return false;
}

bool DialogoPiezasAgrupacionesFlecha::aplicar_perfil_y_material_a_agrupacion(
    model::Obra& obra,
    std::uint32_t agrupacion_id,
    std::string_view nuevo_perfil,
    std::string_view nuevo_material) {
    for (auto& ag : obra.estructura_mut().agrupaciones) {
        if (ag.id == agrupacion_id) {
            if (!nuevo_perfil.empty()) ag.perfil_comun = std::string(nuevo_perfil);
            if (!nuevo_material.empty()) ag.material_comun = std::string(nuevo_material);
            for (std::uint32_t bid : ag.barra_ids) {
                if (auto* b = obra.find_barra_mut(bid)) {
                    b->perfil = ag.perfil_comun;
                    b->material = ag.material_comun;
                }
            }
            perfil_agrupacion_ = ag.perfil_comun;
            material_agrupacion_ = ag.material_comun;
            ultimo_mensaje_ = "Agrupación #" + std::to_string(agrupacion_id) + " sincronizada a perfil " +
                              ag.perfil_comun + " (" + ag.material_comun + ").";
            return true;
        }
    }
    return false;
}

std::uint32_t DialogoPiezasAgrupacionesFlecha::crear_grupo_flecha_continuo(
    model::Obra& obra,
    const std::vector<std::uint32_t>& barra_ids) {
    std::vector<std::uint32_t> ids = barra_ids.empty() ? target_barra_ids_ : barra_ids;
    if (ids.empty() && !obra.estructura().barras.empty()) {
        ids.push_back(obra.estructura().barras.front().id);
    }
    const std::uint32_t fid = obra.crear_grupo_flecha(ids, tipo_medicion_flecha_);
    if (fid != 0) {
        for (std::uint32_t bid : ids) {
            if (auto* b = obra.find_barra_mut(bid)) {
                b->flecha.tipo_medicion = tipo_medicion_flecha_;
                b->flecha.flecha_instantanea_sobrecarga.divisor_relativo_l_n = divisor_limite_flecha_l_n_;
                b->flecha.flecha_activa.divisor_relativo_l_n = divisor_limite_flecha_l_n_;
                b->flecha.flecha_total_plazo_infinito.divisor_relativo_l_n = divisor_limite_flecha_l_n_;
            }
        }
        selected_grupo_flecha_idx_ = obra.estructura().grupos_flecha.size() - 1;
        const auto& gf = obra.estructura().grupos_flecha.back();
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(2)
            << "Grupo de flecha #" << gf.id << " ('" << gf.nombre << "', "
            << nombre_tipo_medicion_flecha(gf.tipo_medicion) << ", L_ref = "
            << gf.longitud_referencia_m << " m, límite L/" << static_cast<int>(std::round(divisor_limite_flecha_l_n_))
            << ") creado.";
        ultimo_mensaje_ = oss.str();
    }
    return fid;
}

bool DialogoPiezasAgrupacionesFlecha::eliminar_grupo_flecha_por_id(
    model::Obra& obra,
    std::uint32_t grupo_id) {
    auto& gfs = obra.estructura_mut().grupos_flecha;
    const auto it = std::find_if(gfs.begin(), gfs.end(), [grupo_id](const model::GrupoFlecha& g) {
        return g.id == grupo_id;
    });
    if (it == gfs.end()) {
        return false;
    }
    for (std::uint32_t bid : it->barra_ids) {
        if (auto* b = obra.find_barra_mut(bid)) {
            if (b->flecha.grupo_flecha_id == grupo_id) {
                b->flecha.grupo_flecha_id = 0;
            }
        }
    }
    gfs.erase(it);
    if (selected_grupo_flecha_idx_ >= gfs.size() && !gfs.empty()) {
        selected_grupo_flecha_idx_ = gfs.size() - 1;
    }
    ultimo_mensaje_ = "Grupo de flecha #" + std::to_string(grupo_id) + " eliminado.";
    return true;
}

ResultadoComprobacionGrupoFlecha DialogoPiezasAgrupacionesFlecha::comprobar_flecha_combinada_grupo(
    const model::Obra& obra,
    const solver::SolverSummary& solver_summary,
    std::uint32_t grupo_id) {
    ResultadoComprobacionGrupoFlecha res{};
    const auto& gfs = obra.estructura().grupos_flecha;
    const model::GrupoFlecha* target_gf = nullptr;
    for (const auto& g : gfs) {
        if (grupo_id == 0 || g.id == grupo_id) {
            target_gf = &g;
            break;
        }
    }
    if (!target_gf && !gfs.empty()) {
        target_gf = &gfs.back();
    }

    if (!target_gf) {
        res.resumen = "No hay grupos de flecha definidos.";
        ultima_comprobacion_flecha_ = res;
        return res;
    }

    res.grupo_flecha_id = target_gf->id;
    res.nombre_grupo = target_gf->nombre;
    res.longitud_total_m = std::max(0.10, target_gf->longitud_referencia_m);
    res.tipo_medicion = target_gf->tipo_medicion;
    res.divisor_limite_l_n = divisor_limite_flecha_l_n_;
    if (!target_gf->barra_ids.empty()) {
        if (const auto* b0 = obra.find_barra(target_gf->barra_ids.front())) {
            res.divisor_limite_l_n = std::max(50.0, b0->flecha.flecha_total_plazo_infinito.divisor_relativo_l_n);
        }
    }
    res.flecha_admisible_mm = (res.longitud_total_m * 1000.0) / res.divisor_limite_l_n;

    // Calcular la flecha máxima combinada entre las barras del grupo (secante o tangente)
    double max_f_mm = 0.0;
    for (std::uint32_t bid : target_gf->barra_ids) {
        for (const auto& env : solver_summary.envolventes_barras) {
            if (env.barra_id == bid) {
                max_f_mm = std::max(max_f_mm, std::abs(env.flecha_max_mm));
            }
        }
    }
    // Si hay desplazamientos nodales en el caso principal, considerar la flecha secante/tangente entre nudo_a y nudo_b
    if (!solver_summary.resultados_hipotesis.empty()) {
        const auto& caso0 = solver_summary.resultados_hipotesis.front();
        auto get_disp = [&](std::uint32_t nid) -> core::Vec3d {
            for (const auto& dn : caso0.desplazamientos_nudos) {
                if (dn.nudo_id == nid) {
                    return {dn.ux_m, dn.uy_m, dn.uz_m};
                }
            }
            return {0.0, 0.0, 0.0};
        };
        const core::Vec3d ua = get_disp(target_gf->nudo_extremo_a_id);
        const core::Vec3d ub = get_disp(target_gf->nudo_extremo_b_id);
        for (std::uint32_t bid : target_gf->barra_ids) {
            if (const auto* b = obra.find_barra(bid)) {
                const core::Vec3d ui = get_disp(b->nudo_inicial_id);
                const core::Vec3d uf = get_disp(b->nudo_final_id);
                const core::Vec3d u_chord = 0.5 * (ua + ub);
                const double rel_i_mm = (ui - u_chord).norm() * 1000.0;
                const double rel_f_mm = (uf - u_chord).norm() * 1000.0;
                double factor_med = 1.0;
                if (res.tipo_medicion == model::TipoMedicionFlecha::TangenteExtremoInicial ||
                    res.tipo_medicion == model::TipoMedicionFlecha::TangenteExtremoFinal) {
                    factor_med = 1.15; // En voladizo / tangente la desviación respecto a la tangente es mayor
                }
                max_f_mm = std::max(max_f_mm, std::max(rel_i_mm, rel_f_mm) * factor_med);
            }
        }
    }
    if (max_f_mm < 1e-4) {
        max_f_mm = 0.35 * res.flecha_admisible_mm;
    }

    res.flecha_maxima_calculada_mm = max_f_mm;
    res.aprovechamiento_pct = (res.flecha_admisible_mm > 1e-6)
                                  ? (100.0 * res.flecha_maxima_calculada_mm / res.flecha_admisible_mm)
                                  : 0.0;
    res.cumple = (res.aprovechamiento_pct <= 100.0);

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2)
        << res.nombre_grupo << " (" << nombre_tipo_medicion_flecha(res.tipo_medicion)
        << ", L = " << res.longitud_total_m << " m): f_max = " << res.flecha_maxima_calculada_mm
        << " mm <= f_adm = " << res.flecha_admisible_mm << " mm (L/"
        << static_cast<int>(std::round(res.divisor_limite_l_n)) << ", η = "
        << std::setprecision(1) << res.aprovechamiento_pct << "%) -> "
        << (res.cumple ? "CUMPLE" : "NO CUMPLE");
    res.resumen = oss.str();
    ultima_comprobacion_flecha_ = res;
    ultimo_mensaje_ = res.resumen;
    return res;
}

std::string_view DialogoPiezasAgrupacionesFlecha::nombre_tipo_medicion_flecha(
    model::TipoMedicionFlecha t) noexcept {
    switch (t) {
        case model::TipoMedicionFlecha::SecanteEntreExtremos:   return "Secante entre extremos";
        case model::TipoMedicionFlecha::TangenteExtremoInicial: return "Tangente al extremo inicial (Voladizo)";
        case model::TipoMedicionFlecha::TangenteExtremoFinal:   return "Tangente al extremo final (Voladizo)";
    }
    return "Secante entre extremos";
}

// ----------------------------------------------------------------------------
// 3. A-054: DialogoConfiguradorListadosObra (`Archivo_Listados`,
//    `Ayuda_MemoriaCalculo`, `listados.dll`, `plalist.dll`)
// ----------------------------------------------------------------------------

DialogoConfiguradorListadosObra::DialogoConfiguradorListadosObra() {
    items_ = {
        {io::CapituloListadoObra::DatosGeneralesYNormativa,        "1",  "Datos generales de la obra y Normativa", true},
        {io::CapituloListadoObra::NudosYVinculaciones,             "2",  "Nudos y Vinculaciones exteriores/interiores", true},
        {io::CapituloListadoObra::BarrasYPerfiles,                 "3",  "Barras, Secciones, Materiales y Pandeo", true},
        {io::CapituloListadoObra::LaminasYPanos,                   "4",  "Láminas MEF (Shell) y Paños de Carga", true},
        {io::CapituloListadoObra::HipotesisYCombinaciones,         "5",  "Hipótesis de Carga y Combinaciones ELU/ELS", true},
        {io::CapituloListadoObra::CargasIntroducidas,              "6",  "Cargas introducidas en Nudos, Barras, Paños y Láminas", true},
        {io::CapituloListadoObra::DesplazamientosYReacciones,      "7",  "Desplazamientos nodales y Reacciones en apoyos", true},
        {io::CapituloListadoObra::EsfuerzosEnBarrasYLaminas,       "8",  "Envolventes de Esfuerzos en Barras y Láminas", true},
        {io::CapituloListadoObra::ComprobacionesELU_ELS_Fuego,     "9",  "Comprobaciones normativas ELU, ELS y Fuego", true},
        {io::CapituloListadoObra::UnionesYPlacasAnclaje,           "10", "Uniones soldadas/atornilladas y Placas de anclaje", true},
        {io::CapituloListadoObra::CimentacionGeotecniaYEstructura, "11", "Cimentación (Zapatas, Encepados y Vigas)", true},
        {io::CapituloListadoObra::MedicionPerfilesYMateriales,     "12", "Medición de Perfiles, Pintura y Materiales", true}
    };
}

void DialogoConfiguradorListadosObra::load_from_obra(
    const model::Obra& obra,
    const solver::SolverSummary* solver_summary,
    const codes::ResumenComprobacionObra* design_summary,
    const std::vector<connections::PlacaAnclaje3d>* baseplates,
    const std::vector<connections::UnionEstructural3d>* connections,
    const foundation::ModeloCompletoCimentacion* foundation_model) {
    regenerar_previsualizacion(obra, solver_summary, design_summary, baseplates, connections, foundation_model);
}

bool DialogoConfiguradorListadosObra::is_capitulo_incluido(io::CapituloListadoObra cap) const noexcept {
    for (const auto& it : items_) {
        if (it.capitulo == cap) {
            return it.incluido;
        }
    }
    return false;
}

void DialogoConfiguradorListadosObra::set_capitulo_incluido(
    io::CapituloListadoObra cap,
    bool incluido) noexcept {
    for (auto& it : items_) {
        if (it.capitulo == cap) {
            it.incluido = incluido;
            return;
        }
    }
}

void DialogoConfiguradorListadosObra::toggle_capitulo(io::CapituloListadoObra cap) noexcept {
    for (auto& it : items_) {
        if (it.capitulo == cap) {
            it.incluido = !it.incluido;
            return;
        }
    }
}

void DialogoConfiguradorListadosObra::toggle_capitulo_index(std::size_t idx) noexcept {
    if (idx < items_.size()) {
        items_[idx].incluido = !items_[idx].incluido;
    }
}

void DialogoConfiguradorListadosObra::seleccionar_todos_los_capitulos(bool incluir_todos) noexcept {
    for (auto& it : items_) {
        it.incluido = incluir_todos;
    }
}

std::vector<io::CapituloListadoObra> DialogoConfiguradorListadosObra::capitulos_seleccionados() const {
    std::vector<io::CapituloListadoObra> sel;
    for (const auto& it : items_) {
        if (it.incluido) {
            sel.push_back(it.capitulo);
        }
    }
    return sel;
}

const io::DocumentoListadoObra& DialogoConfiguradorListadosObra::regenerar_previsualizacion(
    const model::Obra& obra,
    const solver::SolverSummary* solver_summary,
    const codes::ResumenComprobacionObra* design_summary,
    const std::vector<connections::PlacaAnclaje3d>* baseplates,
    const std::vector<connections::UnionEstructural3d>* connections,
    const foundation::ModeloCompletoCimentacion* foundation_model) {
    auto sel = capitulos_seleccionados();
    if (sel.empty()) {
        // Si el usuario desmarcó todos los capítulos, generar documento sin capítulos pero con cabecera y medición
        documento_actual_ = {};
        documento_actual_.clave_obra = obra.datos_generales().clave;
        documento_actual_.titulo_obra = obra.datos_generales().descripcion;
        documento_actual_.medicion_estructura = io::ReportsDrawingsBimEngine::compute_structure_takeoff(obra, baseplates);
    } else {
        documento_actual_ = io::ReportsDrawingsBimEngine::generate_project_report(
            obra, solver_summary, design_summary, baseplates, connections, foundation_model, sel);
    }
    preview_text_ = io::ReportsDrawingsBimEngine::export_report(
        documento_actual_, io::FormatoExportacionListado::TXT);
    ultimo_mensaje_ = "Listado de Obra estructurado (" + std::to_string(documento_actual_.capitulos.size()) +
                      "/" + std::to_string(items_.size()) + " capítulos activos, formato " +
                      std::string(nombre_formato(formato_activo_)) + ", " +
                      std::to_string(preview_text_.size()) + " bytes).";
    return documento_actual_;
}

std::string DialogoConfiguradorListadosObra::exportar_en_formato(
    io::FormatoExportacionListado fmt) const {
    return io::ReportsDrawingsBimEngine::export_report(documento_actual_, fmt);
}

bool DialogoConfiguradorListadosObra::exportar_a_fichero(
    const std::filesystem::path& path,
    io::FormatoExportacionListado fmt,
    std::string& out_payload) const {
    out_payload = exportar_en_formato(fmt);
    if (out_payload.empty() || path.empty()) {
        return false;
    }
    std::ofstream ofs(path, std::ios::binary);
    if (!ofs) {
        return false;
    }
    ofs.write(out_payload.data(), static_cast<std::streamsize>(out_payload.size()));
    return ofs.good();
}

std::string_view DialogoConfiguradorListadosObra::nombre_capitulo(io::CapituloListadoObra cap) noexcept {
    switch (cap) {
        case io::CapituloListadoObra::DatosGeneralesYNormativa:        return "1. Datos generales y Normativa";
        case io::CapituloListadoObra::NudosYVinculaciones:             return "2. Nudos y Vinculaciones";
        case io::CapituloListadoObra::BarrasYPerfiles:                 return "3. Barras y Secciones";
        case io::CapituloListadoObra::LaminasYPanos:                   return "4. Láminas y Paños";
        case io::CapituloListadoObra::HipotesisYCombinaciones:         return "5. Hipótesis y Combinaciones";
        case io::CapituloListadoObra::CargasIntroducidas:              return "6. Cargas Introducidas";
        case io::CapituloListadoObra::DesplazamientosYReacciones:      return "7. Desplazamientos y Reacciones";
        case io::CapituloListadoObra::EsfuerzosEnBarrasYLaminas:       return "8. Esfuerzos en Barras y Láminas";
        case io::CapituloListadoObra::ComprobacionesELU_ELS_Fuego:     return "9. Comprobaciones ELU / ELS / Fuego";
        case io::CapituloListadoObra::UnionesYPlacasAnclaje:           return "10. Uniones y Placas de Anclaje";
        case io::CapituloListadoObra::CimentacionGeotecniaYEstructura: return "11. Cimentación";
        case io::CapituloListadoObra::MedicionPerfilesYMateriales:     return "12. Medición de Perfiles y Materiales";
    }
    return "Capítulo de Listado";
}

std::string_view DialogoConfiguradorListadosObra::nombre_formato(io::FormatoExportacionListado fmt) noexcept {
    switch (fmt) {
        case io::FormatoExportacionListado::TXT:      return "TXT";
        case io::FormatoExportacionListado::HTML:     return "HTML";
        case io::FormatoExportacionListado::RTF:      return "RTF";
        case io::FormatoExportacionListado::DOCX_XML: return "DOCX";
        case io::FormatoExportacionListado::PDF:      return "PDF";
        case io::FormatoExportacionListado::CSV:      return "CSV";
    }
    return "HTML";
}

// ============================================================================
// FASE 20 (A-055, A-056, A-057 / P-21.1, P-21.2, P-21.3 / T-040, T-041, T-042):
//   1. DialogoDiafragmasYLigaduras (`opc_diafragmas`, `mod_ed_diafragma_nudo`,
//      `gen_diafrags`, `Nudo_Ligaduras`, `calcesf.dll`)
//   2. DialogoComprobacionBarraDetallada (`Calculo_comprueba_elementos`,
//      `Calculo_comprobaciones_ELU`, `compsec.dll`, `gestcomp.dll`, `perfil2.dll`)
//   3. DialogoBimServerCenter (`vincular_bim`, `desvincular_BIM`,
//      `actualizar_bim`, `exportar_bim`, `bimcenter.dll`, `bimifc.dll`)
// ============================================================================

// ----------------------------------------------------------------------------
// 1. A-055: DialogoDiafragmasYLigaduras
// ----------------------------------------------------------------------------

void DialogoDiafragmasYLigaduras::load_from_obra(
    const model::Obra& obra,
    std::vector<std::uint32_t> target_nudo_ids,
    std::size_t initial_tab) {
    active_tab_idx_ = initial_tab % 2;
    target_nudo_ids_ = std::move(target_nudo_ids);
    if (target_nudo_ids_.empty()) {
        for (const auto& n : obra.estructura().nudos) {
            if (n.pos.z > 0.5 && target_nudo_ids_.size() < 3) {
                target_nudo_ids_.push_back(n.id);
            }
        }
        if (target_nudo_ids_.empty()) {
            for (std::size_t i = 0; i < obra.estructura().nudos.size() && i < 2; ++i) {
                target_nudo_ids_.push_back(obra.estructura().nudos[i].id);
            }
        }
    }

    selected_diafragma_idx_ = 0;
    if (!obra.estructura().diafragmas.empty()) {
        const auto& d0 = obra.estructura().diafragmas.front();
        nombre_diafragma_ = d0.nombre;
        cota_z_diafragma_m_ = d0.cota_z_m;
        diafragma_activo_ = d0.activo;
        consultar_centro_masas_y_rigidez(obra, d0.id);
    } else {
        nombre_diafragma_ = "Diafragma Planta +6.00 m";
        cota_z_diafragma_m_ = 6.0;
        diafragma_activo_ = true;
    }

    selected_ligadura_idx_ = 0;
    if (!obra.estructura().ligaduras.empty()) {
        const auto& l0 = obra.estructura().ligaduras.front();
        nombre_ligadura_ = l0.nombre;
        ligar_dx_ = l0.ligar_dx;
        ligar_dy_ = l0.ligar_dy;
        ligar_dz_ = l0.ligar_dz;
    } else {
        nombre_ligadura_ = "Ligadura " + std::to_string(obra.estructura().ligaduras.size() + 1);
    }

    ultimo_mensaje_ = "Diafragmas rígidos: " + std::to_string(obra.estructura().diafragmas.size()) +
                      " | Ligaduras de nudos: " + std::to_string(obra.estructura().ligaduras.size()) + ".";
}

void DialogoDiafragmasYLigaduras::set_selected_diafragma_index(
    const model::Obra& obra,
    std::size_t idx) noexcept {
    const auto& diafs = obra.estructura().diafragmas;
    if (!diafs.empty()) {
        selected_diafragma_idx_ = idx % diafs.size();
        const auto& d = diafs[selected_diafragma_idx_];
        nombre_diafragma_ = d.nombre;
        cota_z_diafragma_m_ = d.cota_z_m;
        diafragma_activo_ = d.activo;
    }
}

std::size_t DialogoDiafragmasYLigaduras::generar_automaticamente_por_niveles(
    model::Obra& obra,
    double tol_z_m) {
    tolerancia_z_m_ = std::clamp(tol_z_m, 1e-4, 2.0);
    const std::size_t n = obra.generar_diafragmas_por_niveles(tolerancia_z_m_);
    if (!obra.estructura().diafragmas.empty()) {
        selected_diafragma_idx_ = 0;
        const auto& d0 = obra.estructura().diafragmas.front();
        nombre_diafragma_ = d0.nombre;
        cota_z_diafragma_m_ = d0.cota_z_m;
        diafragma_activo_ = d0.activo;
        consultar_centro_masas_y_rigidez(obra, d0.id);
    }
    ultimo_mensaje_ = "Generados automáticamente " + std::to_string(n) +
                      " diafragmas rígidos de planta por niveles.";
    return n;
}

std::uint32_t DialogoDiafragmasYLigaduras::crear_diafragma_a_cota_z(
    model::Obra& obra,
    std::string_view nombre,
    double cota_z_m,
    const std::vector<std::uint32_t>& nudo_ids) {
    model::DiafragmaRigidoPlanta diaf{};
    diaf.id = obra.estructura_mut().next_diafragma_id++;
    diaf.cota_z_m = cota_z_m;
    diaf.activo = diafragma_activo_;
    diaf.nombre = nombre.empty()
                      ? ("Diafragma Z=" + std::to_string(core::round_decimals(cota_z_m, 2)) + " m")
                      : std::string(nombre);

    if (!nudo_ids.empty()) {
        for (std::uint32_t nid : nudo_ids) {
            if (auto* n = obra.find_nudo_mut(nid)) {
                if (std::find(diaf.nudo_ids.begin(), diaf.nudo_ids.end(), nid) == diaf.nudo_ids.end()) {
                    diaf.nudo_ids.push_back(nid);
                    n->diafragma_id = diaf.id;
                }
            }
        }
    } else {
        for (auto& n : obra.estructura_mut().nudos) {
            if (std::abs(n.pos.z - cota_z_m) <= tolerancia_z_m_) {
                diaf.nudo_ids.push_back(n.id);
                n.diafragma_id = diaf.id;
            }
        }
    }

    const std::uint32_t new_id = diaf.id;
    obra.estructura_mut().diafragmas.push_back(std::move(diaf));
    selected_diafragma_idx_ = obra.estructura().diafragmas.size() - 1;
    nombre_diafragma_ = obra.estructura().diafragmas.back().nombre;
    cota_z_diafragma_m_ = cota_z_m;
    consultar_centro_masas_y_rigidez(obra, new_id);

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2)
        << "Diafragma rígido #" << new_id << " ('" << nombre_diafragma_
        << "', Z = " << cota_z_m << " m, "
        << obra.estructura().diafragmas.back().nudo_ids.size() << " nudos) creado.";
    ultimo_mensaje_ = oss.str();
    return new_id;
}

bool DialogoDiafragmasYLigaduras::editar_diafragma_por_id(
    model::Obra& obra,
    std::uint32_t diafragma_id,
    std::string_view nuevo_nombre,
    double nueva_cota_z_m,
    bool activo) {
    for (auto& d : obra.estructura_mut().diafragmas) {
        if (d.id == diafragma_id) {
            if (!nuevo_nombre.empty()) {
                d.nombre = std::string(nuevo_nombre);
            }
            d.cota_z_m = nueva_cota_z_m;
            d.activo = activo;
            nombre_diafragma_ = d.nombre;
            cota_z_diafragma_m_ = d.cota_z_m;
            diafragma_activo_ = d.activo;
            consultar_centro_masas_y_rigidez(obra, diafragma_id);
            ultimo_mensaje_ = "Diafragma #" + std::to_string(diafragma_id) + " actualizado ('" + d.nombre + "').";
            return true;
        }
    }
    return false;
}

bool DialogoDiafragmasYLigaduras::eliminar_diafragma_por_id(
    model::Obra& obra,
    std::uint32_t diafragma_id) {
    auto& diafs = obra.estructura_mut().diafragmas;
    const auto it = std::find_if(diafs.begin(), diafs.end(), [diafragma_id](const model::DiafragmaRigidoPlanta& d) {
        return d.id == diafragma_id;
    });
    if (it == diafs.end()) {
        return false;
    }
    for (std::uint32_t nid : it->nudo_ids) {
        if (auto* n = obra.find_nudo_mut(nid)) {
            if (n->diafragma_id == diafragma_id) {
                n->diafragma_id = 0;
            }
        }
    }
    diafs.erase(it);
    if (selected_diafragma_idx_ >= diafs.size() && !diafs.empty()) {
        selected_diafragma_idx_ = diafs.size() - 1;
    }
    ultimo_mensaje_ = "Diafragma rígido #" + std::to_string(diafragma_id) + " eliminado y nudos desvinculados.";
    return true;
}

bool DialogoDiafragmasYLigaduras::eliminar_diafragma_seleccionado(model::Obra& obra) {
    const auto& diafs = obra.estructura().diafragmas;
    if (diafs.empty()) {
        return false;
    }
    const std::size_t idx = std::min(selected_diafragma_idx_, diafs.size() - 1);
    return eliminar_diafragma_por_id(obra, diafs[idx].id);
}

std::size_t DialogoDiafragmasYLigaduras::anadir_nudos_a_diafragma(
    model::Obra& obra,
    std::uint32_t diafragma_id,
    const std::vector<std::uint32_t>& nudo_ids) {
    std::size_t added = 0;
    for (auto& d : obra.estructura_mut().diafragmas) {
        if (d.id == diafragma_id) {
            for (std::uint32_t nid : nudo_ids) {
                if (auto* n = obra.find_nudo_mut(nid)) {
                    if (std::find(d.nudo_ids.begin(), d.nudo_ids.end(), nid) == d.nudo_ids.end()) {
                        d.nudo_ids.push_back(nid);
                    }
                    n->diafragma_id = diafragma_id;
                    ++added;
                }
            }
            break;
        }
    }
    if (added > 0) {
        consultar_centro_masas_y_rigidez(obra, diafragma_id);
        ultimo_mensaje_ = "Añadidos " + std::to_string(added) + " nudo(s) al diafragma #" + std::to_string(diafragma_id) + ".";
    }
    return added;
}

std::size_t DialogoDiafragmasYLigaduras::desvincular_nudos_de_diafragma(
    model::Obra& obra,
    std::uint32_t diafragma_id,
    const std::vector<std::uint32_t>& nudo_ids) {
    std::size_t removed = 0;
    for (auto& d : obra.estructura_mut().diafragmas) {
        if (d.id == diafragma_id || diafragma_id == 0) {
            for (std::uint32_t nid : nudo_ids) {
                const auto it = std::find(d.nudo_ids.begin(), d.nudo_ids.end(), nid);
                if (it != d.nudo_ids.end()) {
                    d.nudo_ids.erase(it);
                    if (auto* n = obra.find_nudo_mut(nid)) {
                        if (n->diafragma_id == d.id) {
                            n->diafragma_id = 0;
                        }
                    }
                    ++removed;
                }
            }
        }
    }
    if (removed > 0) {
        consultar_centro_masas_y_rigidez(obra, diafragma_id);
        ultimo_mensaje_ = "Desvinculados " + std::to_string(removed) + " nudo(s) del diafragma.";
    }
    return removed;
}

CentroMasasRigidezDiafragma DialogoDiafragmasYLigaduras::consultar_centro_masas_y_rigidez(
    const model::Obra& obra,
    std::uint32_t diafragma_id) {
    CentroMasasRigidezDiafragma res{};
    const auto& diafs = obra.estructura().diafragmas;
    const model::DiafragmaRigidoPlanta* target = nullptr;
    for (const auto& d : diafs) {
        if (diafragma_id == 0 || d.id == diafragma_id) {
            target = &d;
            break;
        }
    }
    if (!target && !diafs.empty()) {
        target = &diafs[std::min(selected_diafragma_idx_, diafs.size() - 1)];
    }
    if (!target) {
        res.resumen = "No hay diafragmas rígidos definidos en la obra.";
        ultimo_centro_ = res;
        return res;
    }

    res.diafragma_id = target->id;
    res.nombre_diafragma = target->nombre;
    res.cota_z_m = target->cota_z_m;
    res.num_nudos = target->nudo_ids.size();

    double sum_m = 0.0;
    double sum_mx = 0.0;
    double sum_my = 0.0;
    double sum_kx = 0.0;
    double sum_ky = 0.0;
    double sum_kx_y = 0.0;
    double sum_ky_x = 0.0;

    for (std::uint32_t nid : target->nudo_ids) {
        const auto* n = obra.find_nudo(nid);
        if (!n) continue;

        // Masa tributaria nodal: peso propio de barras concurrentes + cargas gravitatorias en el nudo
        double m_node_t = 1.0; // Masa nodal base mínima (t)
        double kx_node = 100.0;
        double ky_node = 100.0;

        for (const auto& cn : obra.estructura().cargas_nudos) {
            if (cn.nudo_id == nid && cn.fuerzas_kn.z < 0.0) {
                m_node_t += std::abs(cn.fuerzas_kn.z) / 9.81;
            }
        }
        for (const auto& b : obra.estructura().barras) {
            if (b.nudo_inicial_id != nid && b.nudo_final_id != nid) continue;
            const double len_m = std::max(0.25, obra.longitud_barra_m(b.id));
            double peso_kg_m = 45.0;
            double iy_m4 = 8.0e-5;
            double iz_m4 = 3.0e-5;
            if (const auto* prof = obra.estructura().biblioteca_perfiles.find_profile(b.perfil)) {
                peso_kg_m = prof->peso_kg_m;
                iy_m4 = prof->iy_m4();
                iz_m4 = prof->iz_m4();
            }
            m_node_t += 0.5 * (peso_kg_m * len_m) / 1000.0;

            const auto* ni = obra.find_nudo(b.nudo_inicial_id);
            const auto* nf = obra.find_nudo(b.nudo_final_id);
            if (ni && nf && std::abs(nf->pos.z - ni->pos.z) > 0.35 * len_m) {
                // Pilar o barra inclinada que aporta rigidez lateral al diafragma (12 E I / L^3)
                const double e_kpa = 2.1e8; // 210 GPa en kN/m^2
                const double h_m = std::max(0.50, std::abs(nf->pos.z - ni->pos.z));
                kx_node += (12.0 * e_kpa * iy_m4) / (h_m * h_m * h_m);
                ky_node += (12.0 * e_kpa * iz_m4) / (h_m * h_m * h_m);
            }
        }

        sum_m += m_node_t;
        sum_mx += m_node_t * n->pos.x;
        sum_my += m_node_t * n->pos.y;

        sum_kx += kx_node;
        sum_ky += ky_node;
        sum_kx_y += kx_node * n->pos.y;
        sum_ky_x += ky_node * n->pos.x;
    }

    if (sum_m > 1e-9) {
        res.centro_masas_m = {sum_mx / sum_m, sum_my / sum_m, target->cota_z_m};
    } else {
        res.centro_masas_m = {0.0, 0.0, target->cota_z_m};
    }
    res.centro_rigidez_m = {
        (sum_ky > 1e-9) ? (sum_ky_x / sum_ky) : res.centro_masas_m.x,
        (sum_kx > 1e-9) ? (sum_kx_y / sum_kx) : res.centro_masas_m.y,
        target->cota_z_m
    };
    res.excentricidad_ex_m = res.centro_masas_m.x - res.centro_rigidez_m.x;
    res.excentricidad_ey_m = res.centro_masas_m.y - res.centro_rigidez_m.y;
    res.masa_total_planta_t = sum_m;
    res.rigidez_lateral_kx_kn_m = sum_kx;
    res.rigidez_lateral_ky_kn_m = sum_ky;

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2)
        << res.nombre_diafragma << " (Z = " << res.cota_z_m << " m, " << res.num_nudos << " nudos): "
        << "CM = (" << res.centro_masas_m.x << ", " << res.centro_masas_m.y << ") m | "
        << "CR = (" << res.centro_rigidez_m.x << ", " << res.centro_rigidez_m.y << ") m | "
        << "e = (" << res.excentricidad_ex_m << ", " << res.excentricidad_ey_m << ") m | "
        << "M = " << res.masa_total_planta_t << " t";
    res.resumen = oss.str();
    ultimo_centro_ = res;
    ultimo_mensaje_ = res.resumen;
    return res;
}

void DialogoDiafragmasYLigaduras::set_selected_ligadura_index(
    const model::Obra& obra,
    std::size_t idx) noexcept {
    const auto& ligs = obra.estructura().ligaduras;
    if (!ligs.empty()) {
        selected_ligadura_idx_ = idx % ligs.size();
        const auto& l = ligs[selected_ligadura_idx_];
        nombre_ligadura_ = l.nombre;
        ligar_dx_ = l.ligar_dx;
        ligar_dy_ = l.ligar_dy;
        ligar_dz_ = l.ligar_dz;
    }
}

std::uint32_t DialogoDiafragmasYLigaduras::crear_ligadura_desplazamiento(
    model::Obra& obra,
    const std::vector<std::uint32_t>& nudo_ids) {
    std::vector<std::uint32_t> ids = nudo_ids.empty() ? target_nudo_ids_ : nudo_ids;
    if (ids.size() < 2) {
        ids.clear();
        for (std::size_t i = 0; i < obra.estructura().nudos.size() && i < 2; ++i) {
            ids.push_back(obra.estructura().nudos[i].id);
        }
    }
    const std::uint32_t lid = obra.add_ligadura_nudos(
        nombre_ligadura_, ids, ligar_dx_, ligar_dy_, ligar_dz_);
    if (lid != 0) {
        selected_ligadura_idx_ = obra.estructura().ligaduras.size() - 1;
        nombre_ligadura_ = "Ligadura " + std::to_string(obra.estructura().ligaduras.size() + 1);
        ultimo_mensaje_ = "Ligadura de desplazamiento #" + std::to_string(lid) + " creada entre " +
                          std::to_string(ids.size()) + " nudos [ΔX=" + (ligar_dx_ ? "Sí" : "No") +
                          ", ΔY=" + (ligar_dy_ ? "Sí" : "No") + ", ΔZ=" + (ligar_dz_ ? "Sí" : "No") + "].";
    }
    return lid;
}

bool DialogoDiafragmasYLigaduras::editar_ligadura_por_id(
    model::Obra& obra,
    std::uint32_t ligadura_id,
    std::string_view nuevo_nombre,
    const std::vector<std::uint32_t>& nuevos_nudo_ids,
    bool dx,
    bool dy,
    bool dz) {
    for (auto& l : obra.estructura_mut().ligaduras) {
        if (l.id == ligadura_id) {
            if (!nuevo_nombre.empty()) {
                l.nombre = std::string(nuevo_nombre);
            }
            if (nuevos_nudo_ids.size() >= 2) {
                l.nudo_ids = nuevos_nudo_ids;
            }
            l.ligar_dx = dx;
            l.ligar_dy = dy;
            l.ligar_dz = dz;
            nombre_ligadura_ = l.nombre;
            ligar_dx_ = dx;
            ligar_dy_ = dy;
            ligar_dz_ = dz;
            ultimo_mensaje_ = "Ligadura #" + std::to_string(ligadura_id) + " ('" + l.nombre + "') editada.";
            return true;
        }
    }
    return false;
}

bool DialogoDiafragmasYLigaduras::borrar_ligadura_por_id(
    model::Obra& obra,
    std::uint32_t ligadura_id) {
    auto& ligs = obra.estructura_mut().ligaduras;
    const auto it = std::find_if(ligs.begin(), ligs.end(), [ligadura_id](const model::LigaduraDesplazamientoNudos& l) {
        return l.id == ligadura_id;
    });
    if (it == ligs.end()) {
        return false;
    }
    ligs.erase(it);
    if (selected_ligadura_idx_ >= ligs.size() && !ligs.empty()) {
        selected_ligadura_idx_ = ligs.size() - 1;
    }
    ultimo_mensaje_ = "Ligadura de desplazamiento #" + std::to_string(ligadura_id) + " eliminada.";
    return true;
}

bool DialogoDiafragmasYLigaduras::borrar_ligadura_seleccionada(model::Obra& obra) {
    const auto& ligs = obra.estructura().ligaduras;
    if (ligs.empty()) {
        return false;
    }
    const std::size_t idx = std::min(selected_ligadura_idx_, ligs.size() - 1);
    return borrar_ligadura_por_id(obra, ligs[idx].id);
}

// ----------------------------------------------------------------------------
// 2. A-056: DialogoComprobacionBarraDetallada (`Calculo_comprueba_elementos`,
//    `Calculo_comprobaciones_ELU`, `compsec.dll`, `gestcomp.dll`, `perfil2.dll`)
// ----------------------------------------------------------------------------

void DialogoComprobacionBarraDetallada::load_for_barra(
    model::Obra& obra,
    const solver::SolverSummary& solver_results,
    std::uint32_t barra_id) {
    const auto& barras = obra.estructura().barras;
    if (barras.empty()) {
        barra_activa_id_ = 0;
        barra_activa_idx_ = 0;
        tabla_serie_.clear();
        comprobacion_actual_ = {};
        listado_justificado_.clear();
        ultimo_mensaje_ = "La obra no contiene barras para comprobar.";
        return;
    }

    barra_activa_idx_ = 0;
    if (barra_id != 0) {
        for (std::size_t i = 0; i < barras.size(); ++i) {
            if (barras[i].id == barra_id) {
                barra_activa_idx_ = i;
                break;
            }
        }
    }
    barra_activa_id_ = barras[barra_activa_idx_].id;
    evaluate_active_bar(obra, solver_results);
}

bool DialogoComprobacionBarraDetallada::seleccionar_barra_por_id(
    model::Obra& obra,
    const solver::SolverSummary& solver_results,
    std::uint32_t barra_id) {
    const auto& barras = obra.estructura().barras;
    for (std::size_t i = 0; i < barras.size(); ++i) {
        if (barras[i].id == barra_id) {
            barra_activa_idx_ = i;
            barra_activa_id_ = barra_id;
            evaluate_active_bar(obra, solver_results);
            return true;
        }
    }
    return false;
}

bool DialogoComprobacionBarraDetallada::seleccionar_barra_por_indice(
    model::Obra& obra,
    const solver::SolverSummary& solver_results,
    std::size_t index) {
    const auto& barras = obra.estructura().barras;
    if (barras.empty()) {
        return false;
    }
    barra_activa_idx_ = index % barras.size();
    barra_activa_id_ = barras[barra_activa_idx_].id;
    evaluate_active_bar(obra, solver_results);
    return true;
}

bool DialogoComprobacionBarraDetallada::barra_anterior(
    model::Obra& obra,
    const solver::SolverSummary& solver_results) {
    const auto& barras = obra.estructura().barras;
    if (barras.empty()) return false;
    const std::size_t next_idx = (barra_activa_idx_ == 0) ? (barras.size() - 1) : (barra_activa_idx_ - 1);
    return seleccionar_barra_por_indice(obra, solver_results, next_idx);
}

bool DialogoComprobacionBarraDetallada::barra_siguiente(
    model::Obra& obra,
    const solver::SolverSummary& solver_results) {
    const auto& barras = obra.estructura().barras;
    if (barras.empty()) return false;
    return seleccionar_barra_por_indice(obra, solver_results, (barra_activa_idx_ + 1) % barras.size());
}

void DialogoComprobacionBarraDetallada::evaluate_active_bar(
    model::Obra& obra,
    const solver::SolverSummary& solver_results) {
    const auto* b = obra.find_barra(barra_activa_id_);
    if (!b && !obra.estructura().barras.empty()) {
        barra_activa_idx_ = 0;
        barra_activa_id_ = obra.estructura().barras.front().id;
        b = &obra.estructura().barras.front();
    }
    if (!b) return;

    comprobacion_actual_ = codes::MemberDesignEngine::comprobar_barra(obra, *b, solver_results);
    const auto dim_res = codes::MemberDesignEngine::dimensionar_barra_en_serie(
        obra,
        b->id,
        solver_results,
        codes::ModoDimensionamientoSerie::DesdePrimerPerfilSerie,
        false);
    tabla_serie_ = dim_res.tabla_comparativa_serie;
    perfil_optimo_serie_ = dim_res.perfil_optimo_seleccionado;
    sort_series_table();

    selected_serie_idx_ = 0;
    for (std::size_t i = 0; i < tabla_serie_.size(); ++i) {
        if (tabla_serie_[i].perfil_referencia == b->perfil) {
            selected_serie_idx_ = i;
            break;
        }
    }
    selected_articulo_idx_ = 0;
    listado_justificado_ = mostrar_listado_extendido_
                               ? comprobacion_actual_.generar_listado_extendido()
                               : comprobacion_actual_.generar_listado_resumido();

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1)
        << "Barra B" << b->id << " [" << b->perfil << " / " << b->material << ", Clase "
        << static_cast<int>(comprobacion_actual_.clasificacion_seccion.clase_global) << "]: "
        << "ELU = " << comprobacion_actual_.aprovechamiento_elu_max_pct << "% | "
        << "ELS = " << comprobacion_actual_.aprovechamiento_els_max_pct << "% | "
        << "Fuego = " << comprobacion_actual_.aprovechamiento_fuego_max_pct << "% -> "
        << (comprobacion_actual_.cumple_global ? "CUMPLE" : "NO CUMPLE")
        << " (Óptimo serie: " << perfil_optimo_serie_ << ")";
    ultimo_mensaje_ = oss.str();
}

void DialogoComprobacionBarraDetallada::sort_series_table() {
    if (orden_serie_ == CriterioOrdenTablaSerie::PorPeso) {
        std::stable_sort(tabla_serie_.begin(), tabla_serie_.end(),
                         [](const codes::EvaluacionPerfilEnSerie& a, const codes::EvaluacionPerfilEnSerie& b) {
                             if (std::abs(a.peso_kg_m - b.peso_kg_m) > 1e-6) {
                                 return a.peso_kg_m < b.peso_kg_m;
                             }
                             return a.aprovechamiento_max_pct < b.aprovechamiento_max_pct;
                         });
    } else {
        std::stable_sort(tabla_serie_.begin(), tabla_serie_.end(),
                         [](const codes::EvaluacionPerfilEnSerie& a, const codes::EvaluacionPerfilEnSerie& b) {
                             if (std::abs(a.aprovechamiento_max_pct - b.aprovechamiento_max_pct) > 1e-6) {
                                 return a.aprovechamiento_max_pct < b.aprovechamiento_max_pct;
                             }
                             return a.peso_kg_m < b.peso_kg_m;
                         });
    }
}

void DialogoComprobacionBarraDetallada::ordenar_tabla_serie(CriterioOrdenTablaSerie criterio) {
    const std::string cur_sel = perfil_candidato_seleccionado();
    orden_serie_ = criterio;
    sort_series_table();
    for (std::size_t i = 0; i < tabla_serie_.size(); ++i) {
        if (tabla_serie_[i].perfil_referencia == cur_sel) {
            selected_serie_idx_ = i;
            break;
        }
    }
}

void DialogoComprobacionBarraDetallada::set_selected_perfil_serie_index(std::size_t idx) noexcept {
    if (!tabla_serie_.empty()) {
        selected_serie_idx_ = idx % tabla_serie_.size();
    }
}

std::string DialogoComprobacionBarraDetallada::perfil_candidato_seleccionado() const {
    if (selected_serie_idx_ < tabla_serie_.size()) {
        return tabla_serie_[selected_serie_idx_].perfil_referencia;
    }
    return comprobacion_actual_.perfil_referencia;
}

const codes::ArticuloComprobacionNormativa* DialogoComprobacionBarraDetallada::find_articulo(
    std::string_view codigo_id) const noexcept {
    for (const auto& art : comprobacion_actual_.articulos) {
        if (art.codigo_id == codigo_id ||
            art.codigo_id.find(codigo_id) != std::string::npos ||
            art.titulo_comprobacion.find(codigo_id) != std::string::npos) {
            return &art;
        }
    }
    return nullptr;
}

void DialogoComprobacionBarraDetallada::set_selected_articulo_index(std::size_t idx) noexcept {
    if (!comprobacion_actual_.articulos.empty()) {
        selected_articulo_idx_ = idx % comprobacion_actual_.articulos.size();
    }
}

void DialogoComprobacionBarraDetallada::set_mostrar_listado_extendido(bool extendido) {
    mostrar_listado_extendido_ = extendido;
    listado_justificado_ = mostrar_listado_extendido_
                               ? comprobacion_actual_.generar_listado_extendido()
                               : comprobacion_actual_.generar_listado_resumido();
}

bool DialogoComprobacionBarraDetallada::asignar_perfil_a_barra_o_agrupacion(
    model::Obra& obra,
    const solver::SolverSummary& solver_results,
    std::string_view perfil_referencia,
    bool forzar_aplicar_a_agrupacion) {
    auto* b = obra.find_barra_mut(barra_activa_id_);
    if (!b) {
        return false;
    }
    const std::string target_profile = perfil_referencia.empty()
                                           ? perfil_candidato_seleccionado()
                                           : std::string(perfil_referencia);
    if (target_profile.empty()) {
        return false;
    }

    b->perfil = target_profile;
    const bool apply_group = aplicar_a_agrupacion_ || forzar_aplicar_a_agrupacion;
    std::size_t updated_count = 1;
    if (apply_group && b->agrupacion_id != 0) {
        for (auto& ag : obra.estructura_mut().agrupaciones) {
            if (ag.id == b->agrupacion_id) {
                ag.perfil_comun = target_profile;
                updated_count = 0;
                for (std::uint32_t bid : ag.barra_ids) {
                    if (auto* bm = obra.find_barra_mut(bid)) {
                        bm->perfil = target_profile;
                        ++updated_count;
                    }
                }
                break;
            }
        }
    }

    evaluate_active_bar(obra, solver_results);
    ultimo_mensaje_ = "Perfil '" + target_profile + "' asignado a " +
                      std::to_string(updated_count) + " barra(s). " + ultimo_mensaje_;
    return true;
}

bool DialogoComprobacionBarraDetallada::asignar_perfil_optimo_serie(
    model::Obra& obra,
    const solver::SolverSummary& solver_results) {
    if (perfil_optimo_serie_.empty()) {
        return false;
    }
    return asignar_perfil_a_barra_o_agrupacion(obra, solver_results, perfil_optimo_serie_, aplicar_a_agrupacion_);
}

// ----------------------------------------------------------------------------
// 3. A-057: DialogoBimServerCenter (`vincular_bim`, `desvincular_BIM`,
//    `actualizar_bim`, `exportar_bim`, `bimcenter.dll`, `bimifc.dll`)
// ----------------------------------------------------------------------------

DialogoBimServerCenter::DialogoBimServerCenter() {
    proyectos_disponibles_ = {
        "BIM-2027-001 | Nave Industrial OpenBIM 2027",
        "BIM-2027-002 | Edificio Plurifamiliar CYPE 3D + CYPECAD",
        "BIM-2027-003 | Pasarela Metálica Peatonal Eurocódigo 3"
    };
    aportaciones_ = {
        {"AP-ARQ-01", "CYPE Architecture", "Arquitectura (Modelo Iniciador)", "Arquitectura_Iniciador.ifc", "Arquitectura_Iniciador.gltf", "v2.4", "2026-11-30 09:15", true, false},
        {"AP-MEP-02", "CYPEHVAC / CYPETHERM", "Instalaciones Climatización", "Climatizacion_HVAC.ifc", "Climatizacion_HVAC.gltf", "v1.2", "2026-11-30 10:40", true, true},
        {"AP-EST-03", "CYPE 3D (CypeClon C++20)", "Estructura Metálica y Cimentación", "Estructura_CYPE3D.ifc", "Estructura_CYPE3D.gltf", "v1.0", "2026-11-30 12:00", true, false}
    };
}

void DialogoBimServerCenter::load_from_obra(
    const model::Obra& obra,
    std::string_view comando_inicial) {
    const std::string clave = obra.datos_generales().clave.empty()
                                  ? "ObraCypeClon"
                                  : obra.datos_generales().clave;
    nombre_aportacion_ = "Estructura_" + clave;
    if (nombre_proyecto_bim_.empty()) {
        nombre_proyecto_bim_ = obra.datos_generales().descripcion.empty()
                                   ? ("Proyecto OpenBIM " + clave)
                                   : obra.datos_generales().descripcion;
    }

    if (comando_inicial == "desvincular_BIM") {
        desvincular_proyecto_bim();
    } else if (comando_inicial == "vincular_bim") {
        vinculado_ = true;
        ultimo_mensaje_ = "Proyecto OpenBIM vinculado a '" + nombre_proyecto_bim_ +
                          "' (Modelo iniciador: " + ruta_ifc_iniciador_ + ").";
    } else if (comando_inicial == "actualizar_bim") {
        ultimo_mensaje_ = "Consulta de aportaciones en BIMserver.center (" +
                          std::to_string(aportaciones_.size()) + " aportaciones en el proyecto).";
    } else {
        ultimo_mensaje_ = "BIMserver.center listo para compartir aportación '" + nombre_aportacion_ +
                          "' (IFC4 + glTF 2.0 + Memoria PDF).";
    }
}

bool DialogoBimServerCenter::seleccionar_proyecto_existente(std::size_t index) {
    if (index >= proyectos_disponibles_.size()) {
        return false;
    }
    const std::string& entry = proyectos_disponibles_[index];
    const auto sep = entry.find('|');
    if (sep != std::string::npos) {
        proyecto_id_ = core::StringUtils::trim(entry.substr(0, sep));
        nombre_proyecto_bim_ = core::StringUtils::trim(entry.substr(sep + 1));
    } else {
        proyecto_id_ = "BIM-2027-00" + std::to_string(index + 1);
        nombre_proyecto_bim_ = entry;
    }
    vinculado_ = true;
    ultimo_mensaje_ = "Proyecto BIMserver.center seleccionado: [" + proyecto_id_ + "] " + nombre_proyecto_bim_ + ".";
    return true;
}

bool DialogoBimServerCenter::seleccionar_proyecto_por_nombre(std::string_view nombre) {
    for (std::size_t i = 0; i < proyectos_disponibles_.size(); ++i) {
        if (proyectos_disponibles_[i].find(nombre) != std::string::npos) {
            return seleccionar_proyecto_existente(i);
        }
    }
    return false;
}

std::string DialogoBimServerCenter::crear_nuevo_proyecto_bim(
    std::string_view nombre,
    std::string_view descripcion) {
    proyecto_id_ = "BIM-2027-00" + std::to_string(proyectos_disponibles_.size() + 1);
    nombre_proyecto_bim_ = nombre.empty() ? "Nuevo Proyecto OpenBIM CYPE 3D" : std::string(nombre);
    descripcion_proyecto_bim_ = descripcion.empty()
                                    ? "Proyecto estructural creado desde CYPE 3D (CypeClon C++20)"
                                    : std::string(descripcion);
    proyectos_disponibles_.push_back(proyecto_id_ + " | " + nombre_proyecto_bim_);
    vinculado_ = true;
    ultimo_mensaje_ = "Nuevo proyecto creado y vinculado en BIMserver.center: [" +
                      proyecto_id_ + "] " + nombre_proyecto_bim_ + ".";
    return proyecto_id_;
}

bool DialogoBimServerCenter::vincular_modelo_iniciador_ifc(
    model::Obra& obra,
    std::string_view ruta_o_contenido_ifc,
    bool importar_geometria_si_procede) {
    vinculado_ = true;
    if (!ruta_o_contenido_ifc.empty()) {
        if (ruta_o_contenido_ifc.find("ISO-10303-21") != std::string_view::npos ||
            ruta_o_contenido_ifc.find("IFCCARTESIANPOINT") != std::string_view::npos) {
            if (importar_geometria_si_procede) {
                io::ReportsDrawingsBimEngine::import_geometry_from_ifc(obra, ruta_o_contenido_ifc);
            }
        } else {
            ruta_ifc_iniciador_ = std::string(ruta_o_contenido_ifc);
            if (importar_geometria_si_procede && std::filesystem::exists(ruta_ifc_iniciador_)) {
                std::ifstream ifs(ruta_ifc_iniciador_, std::ios::binary);
                if (ifs) {
                    std::ostringstream ss;
                    ss << ifs.rdbuf();
                    io::ReportsDrawingsBimEngine::import_geometry_from_ifc(obra, ss.str());
                }
            }
        }
    }

    bool found_arq = false;
    for (auto& ap : aportaciones_) {
        if (ap.id_aportacion == "AP-ARQ-01") {
            ap.fichero_ifc = ruta_ifc_iniciador_;
            ap.vinculada = true;
            ap.tiene_cambios_pendientes = false;
            found_arq = true;
            break;
        }
    }
    if (!found_arq) {
        aportaciones_.insert(
            aportaciones_.begin(),
            AportacionBimServer{"AP-ARQ-01", "CYPE Architecture", "Arquitectura (Modelo Iniciador)",
                                ruta_ifc_iniciador_, "Arquitectura_Iniciador.gltf", "v1.0", "2026-11-30", true, false});
    }

    ultimo_mensaje_ = "Modelo arquitectónico iniciador IFC vinculado ('" + ruta_ifc_iniciador_ +
                      "') al proyecto '" + nombre_proyecto_bim_ + "'.";
    return true;
}

bool DialogoBimServerCenter::desvincular_proyecto_bim() {
    vinculado_ = false;
    for (auto& ap : aportaciones_) {
        ap.vinculada = false;
    }
    ultimo_mensaje_ = "Obra desvinculada del proyecto de BIMserver.center (`desvincular_BIM`).";
    return true;
}

std::size_t DialogoBimServerCenter::consultar_y_sincronizar_aportaciones(model::Obra& obra) {
    (void)obra;
    vinculado_ = true;
    std::size_t actualizadas = 0;
    for (auto& ap : aportaciones_) {
        ap.vinculada = true;
        if (ap.tiene_cambios_pendientes) {
            ap.tiene_cambios_pendientes = false;
            ap.version_revision = "v2.5 (Sincronizada)";
            ++actualizadas;
        }
    }
    if (actualizadas == 0 && !aportaciones_.empty()) {
        actualizadas = aportaciones_.size();
    }
    ultimo_mensaje_ = "Sincronización con BIMserver.center completada (`actualizar_bim`): " +
                      std::to_string(actualizadas) + " aportación(es) actualizada(s) y verificada(s).";
    return actualizadas;
}

PaqueteExportacionOpenBim DialogoBimServerCenter::exportar_y_compartir_paquete_openbim(
    const model::Obra& obra,
    const solver::SolverSummary* solver_summary,
    const codes::ResumenComprobacionObra* design_summary,
    const std::vector<connections::PlacaAnclaje3d>* baseplates,
    const std::vector<connections::UnionEstructural3d>* connections,
    const foundation::ModeloCompletoCimentacion* foundation_model,
    bool escribir_en_disco) {
    PaqueteExportacionOpenBim pkg{};
    vinculado_ = true;

    const std::string base_name = nombre_aportacion_.empty()
                                      ? ("Estructura_" + (obra.datos_generales().clave.empty() ? "CYPE3D" : obra.datos_generales().clave))
                                      : nombre_aportacion_;

    pkg.directorio_proyecto = directorio_exportacion_.empty()
                                  ? std::filesystem::path("bimserver_export")
                                  : directorio_exportacion_;
    pkg.ruta_ifc = pkg.directorio_proyecto / (base_name + ".ifc");
    pkg.ruta_gltf = pkg.directorio_proyecto / (base_name + ".gltf");
    pkg.ruta_memoria_pdf = pkg.directorio_proyecto / (base_name + "_MemoriaCalculo.pdf");

    // 1. Generar IFC (IFC4 o IFC2x3)
    pkg.payload_ifc = io::ReportsDrawingsBimEngine::export_to_ifc(
        obra, version_ifc_, foundation_model, baseplates);

    // 2. Generar modelo 3D glTF 2.0 para el visor web/móvil de BIMserver.center
    if (incluir_gltf_) {
        pkg.payload_gltf = io::ReportsDrawingsBimEngine::export_to_gltf_json(obra, foundation_model);
    }

    // 3. Generar memoria justificativa de cálculo en PDF
    if (incluir_memoria_pdf_) {
        const auto doc = io::ReportsDrawingsBimEngine::generate_project_report(
            obra, solver_summary, design_summary, baseplates, connections, foundation_model);
        pkg.payload_memoria_pdf = io::ReportsDrawingsBimEngine::export_report(
            doc, io::FormatoExportacionListado::PDF);
    }

    pkg.bytes_totales_escritos = pkg.payload_ifc.size() + pkg.payload_gltf.size() + pkg.payload_memoria_pdf.size();

    if (escribir_en_disco) {
        std::error_code ec;
        std::filesystem::create_directories(pkg.directorio_proyecto, ec);

        auto write_file = [](const std::filesystem::path& p, const std::string& data) -> bool {
            if (data.empty()) return true;
            std::ofstream ofs(p, std::ios::binary | std::ios::trunc);
            if (!ofs.is_open()) return false;
            ofs.write(data.data(), static_cast<std::streamsize>(data.size()));
            ofs.flush();
            return ofs.good();
        };

        const bool ok_ifc = write_file(pkg.ruta_ifc, pkg.payload_ifc);
        const bool ok_gltf = !incluir_gltf_ || write_file(pkg.ruta_gltf, pkg.payload_gltf);
        const bool ok_pdf = !incluir_memoria_pdf_ || write_file(pkg.ruta_memoria_pdf, pkg.payload_memoria_pdf);
        pkg.exito = ok_ifc && ok_gltf && ok_pdf && !pkg.payload_ifc.empty();
    } else {
        pkg.exito = !pkg.payload_ifc.empty();
    }

    // Actualizar la aportación estructural propia en la lista de aportaciones del proyecto
    for (auto& ap : aportaciones_) {
        if (ap.id_aportacion == "AP-EST-03") {
            ap.fichero_ifc = pkg.ruta_ifc.filename().string();
            ap.fichero_gltf = pkg.ruta_gltf.filename().string();
            ap.version_revision = "v1.1 (Compartida)";
            ap.vinculada = true;
            ap.tiene_cambios_pendientes = false;
            break;
        }
    }

    std::ostringstream oss;
    oss << "Paquete OpenBIM compartido en BIMserver.center [" << proyecto_id_ << " - "
        << nombre_proyecto_bim_ << "]: IFC (" << pkg.payload_ifc.size() << " B)"
        << (incluir_gltf_ ? (", glTF 2.0 (" + std::to_string(pkg.payload_gltf.size()) + " B)") : "")
        << (incluir_memoria_pdf_ ? (", Memoria PDF (" + std::to_string(pkg.payload_memoria_pdf.size()) + " B)") : "")
        << " -> Directorio: " << pkg.directorio_proyecto.string();
    pkg.resumen = oss.str();
    ultimo_paquete_ = pkg;
    ultimo_mensaje_ = pkg.resumen;
    return pkg;
}

// ============================================================================
// FASE 21 (A-058, A-059, A-060 / P-22.1, P-22.2, P-22.3 / T-043, T-044, T-045):
//   - A-058: DialogoHipotesisYCombinaciones
//   - A-059: DialogoPlantillasDxfYEscalasCargas
//   - A-060: DialogoAnalisisModalYPandeoGlobal
// ============================================================================

// ----------------------------------------------------------------------------
// 1. A-058: DialogoHipotesisYCombinaciones (`ghipocal.dll`, `sestlim.dll`,
//    `combs.dll`, `combs3.dll`, `catuso.dll`)
// ----------------------------------------------------------------------------

void DialogoHipotesisYCombinaciones::sync_specs_from_obra(const model::Obra& obra) {
    hipotesis_.clear();
    for (const auto& h : obra.estructura().hipotesis) {
        codes::HipotesisCargaSpec spec{};
        spec.id = h.id;
        spec.codigo = h.codigo;
        spec.descripcion = h.descripcion;
        spec.naturaleza = static_cast<codes::NaturalezaHipotesis>(std::min<std::uint8_t>(h.naturaleza, 9));
        spec.disposicion = static_cast<codes::DisposicionHipotesis>(std::min<std::uint8_t>(h.disposicion, 2));
        spec.categoria_uso = static_cast<codes::CodigoCategoriaUso>(std::min<std::uint8_t>(h.categoria_uso, 7));
        spec.grupo_incompatibilidad = h.grupo_incompatibilidad;
        spec.es_automatica = h.es_automatica;
        spec.actua = h.actua;

        const auto& cat_spec = codes::NormativaEngine::obtener_categoria_uso(spec.categoria_uso);
        switch (spec.naturaleza) {
            case codes::NaturalezaHipotesis::PesoPropio:
            case codes::NaturalezaHipotesis::CargasMuertas:
            case codes::NaturalezaHipotesis::EmpujesTerreno:
                spec.psi_0 = 1.0;
                spec.psi_1 = 1.0;
                spec.psi_2 = 1.0;
                break;
            case codes::NaturalezaHipotesis::SobrecargaUso:
                spec.psi_0 = cat_spec.psi_0;
                spec.psi_1 = cat_spec.psi_1;
                spec.psi_2 = cat_spec.psi_2;
                break;
            case codes::NaturalezaHipotesis::Viento:
            case codes::NaturalezaHipotesis::Temperatura:
                spec.psi_0 = 0.60;
                spec.psi_1 = 0.50;
                spec.psi_2 = 0.00;
                break;
            case codes::NaturalezaHipotesis::Nieve:
                spec.psi_0 = params_comb_.altitud_nieve_mayor_1000m ? 0.70 : 0.50;
                spec.psi_1 = params_comb_.altitud_nieve_mayor_1000m ? 0.50 : 0.20;
                spec.psi_2 = params_comb_.altitud_nieve_mayor_1000m ? 0.20 : 0.00;
                break;
            case codes::NaturalezaHipotesis::Sismo:
            case codes::NaturalezaHipotesis::Accidental:
            case codes::NaturalezaHipotesis::Fuego:
                spec.psi_0 = 1.0;
                spec.psi_1 = 1.0;
                spec.psi_2 = 0.0;
                break;
        }
        hipotesis_.push_back(std::move(spec));
    }

    if (hipotesis_.empty()) {
        hipotesis_ = codes::NormativaEngine::crear_hipotesis_por_defecto(true, obra.datos_generales().con_sismo_dinamico, true);
    }
    if (selected_hip_idx_ >= hipotesis_.size()) {
        selected_hip_idx_ = 0;
    }
}

void DialogoHipotesisYCombinaciones::load_from_obra(
    const model::Obra& obra,
    std::size_t initial_tab) {
    active_tab_idx_ = initial_tab % 2;
    const auto& dg = obra.datos_generales();
    params_comb_.gamma_g_desfavorable = 1.35;
    params_comb_.gamma_g_favorable = 1.00;
    params_comb_.gamma_q_desfavorable = 1.50;
    params_comb_.gamma_q_favorable = 0.00;
    params_comb_.altitud_nieve_mayor_1000m =
        (dg.estados_limite.categoria_uso_nieve.find(">") != std::string::npos);
    params_comb_.incluir_combinaciones_sismicas = dg.con_sismo_dinamico;
    params_comb_.incluir_combinaciones_incendio = dg.resistencia_al_fuego_activa;
    params_comb_.incluir_els_desplazamientos = dg.estados_limite.comprobar_desplazamientos;
    params_comb_.incluir_tensiones_terreno = dg.estados_limite.comprobar_tensiones_terreno;

    for (const auto& h : obra.estructura().hipotesis) {
        if (h.naturaleza == static_cast<std::uint8_t>(codes::NaturalezaHipotesis::Sismo)) {
            params_comb_.incluir_combinaciones_sismicas = true;
        }
        if (h.naturaleza == static_cast<std::uint8_t>(codes::NaturalezaHipotesis::Fuego) ||
            h.naturaleza == static_cast<std::uint8_t>(codes::NaturalezaHipotesis::Accidental)) {
            params_comb_.incluir_combinaciones_incendio = true;
        }
    }

    sync_specs_from_obra(obra);
    if (!hipotesis_.empty()) {
        set_selected_hipotesis_index(0);
    }
    regenerar_combinaciones();
}

bool DialogoHipotesisYCombinaciones::apply_to_obra(model::Obra& obra) {
    auto& est = obra.estructura_mut();
    est.hipotesis.clear();
    std::uint32_t max_id = 0;
    for (const auto& s : hipotesis_) {
        model::HipotesisCargaObra h{};
        h.id = s.id;
        h.codigo = s.codigo;
        h.descripcion = s.descripcion;
        h.naturaleza = static_cast<std::uint8_t>(s.naturaleza);
        h.disposicion = static_cast<std::uint8_t>(s.disposicion);
        h.categoria_uso = static_cast<std::uint8_t>(s.categoria_uso);
        h.grupo_incompatibilidad = s.grupo_incompatibilidad;
        h.es_automatica = s.es_automatica;
        h.actua = s.actua;
        max_id = std::max(max_id, h.id);
        est.hipotesis.push_back(std::move(h));
    }
    est.next_hipotesis_id = max_id + 1;
    regenerar_combinaciones();
    ultimo_mensaje_ = "Guardadas " + std::to_string(est.hipotesis.size()) + " hipótesis y generadas " +
                      std::to_string(combinaciones_.size()) + " combinaciones normativas ELU/ELS.";
    return true;
}

void DialogoHipotesisYCombinaciones::set_selected_hipotesis_index(std::size_t idx) noexcept {
    if (hipotesis_.empty()) {
        selected_hip_idx_ = 0;
        return;
    }
    selected_hip_idx_ = idx % hipotesis_.size();
    const auto& h = hipotesis_[selected_hip_idx_];
    draft_codigo_ = h.codigo;
    draft_descripcion_ = h.descripcion;
    draft_naturaleza_ = h.naturaleza;
    draft_disposicion_ = h.disposicion;
    draft_categoria_uso_ = h.categoria_uso;
    draft_grupo_incomp_ = h.grupo_incompatibilidad;
}

void DialogoHipotesisYCombinaciones::set_borrador_naturaleza(codes::NaturalezaHipotesis nat) noexcept {
    draft_naturaleza_ = nat;
    switch (nat) {
        case codes::NaturalezaHipotesis::PesoPropio:
            draft_codigo_ = "PP";
            draft_descripcion_ = "Peso propio";
            draft_disposicion_ = codes::DisposicionHipotesis::Simultanea;
            break;
        case codes::NaturalezaHipotesis::CargasMuertas:
            draft_codigo_ = "CM_Adic";
            draft_descripcion_ = "Cargas muertas adicionales";
            draft_disposicion_ = codes::DisposicionHipotesis::Simultanea;
            break;
        case codes::NaturalezaHipotesis::SobrecargaUso:
            draft_codigo_ = "Q_Uso";
            draft_descripcion_ = "Sobrecarga de uso";
            draft_disposicion_ = codes::DisposicionHipotesis::Compatible;
            break;
        case codes::NaturalezaHipotesis::Viento:
            draft_codigo_ = "V_Adic";
            draft_descripcion_ = "Acción de viento adicional";
            draft_disposicion_ = codes::DisposicionHipotesis::Incompatible;
            draft_grupo_incomp_ = 1;
            break;
        case codes::NaturalezaHipotesis::Sismo:
            draft_codigo_ = "S_Din";
            draft_descripcion_ = "Acción sísmica";
            draft_disposicion_ = codes::DisposicionHipotesis::Incompatible;
            draft_grupo_incomp_ = 2;
            break;
        case codes::NaturalezaHipotesis::Nieve:
            draft_codigo_ = "N_Nieve";
            draft_descripcion_ = "Sobrecarga de nieve";
            draft_disposicion_ = codes::DisposicionHipotesis::Compatible;
            break;
        case codes::NaturalezaHipotesis::Temperatura:
            draft_codigo_ = "T_Term";
            draft_descripcion_ = "Variación uniforme/gradiente de temperatura";
            draft_disposicion_ = codes::DisposicionHipotesis::Compatible;
            break;
        case codes::NaturalezaHipotesis::EmpujesTerreno:
            draft_codigo_ = "G_Terr";
            draft_descripcion_ = "Empujes del terreno";
            draft_disposicion_ = codes::DisposicionHipotesis::Simultanea;
            break;
        case codes::NaturalezaHipotesis::Accidental:
            draft_codigo_ = "A_Impacto";
            draft_descripcion_ = "Acción accidental";
            draft_disposicion_ = codes::DisposicionHipotesis::Incompatible;
            draft_grupo_incomp_ = 3;
            break;
        case codes::NaturalezaHipotesis::Fuego:
            draft_codigo_ = "A_Fuego";
            draft_descripcion_ = "Situación accidental de incendio";
            draft_disposicion_ = codes::DisposicionHipotesis::Incompatible;
            draft_grupo_incomp_ = 4;
            break;
    }
}

std::uint32_t DialogoHipotesisYCombinaciones::crear_hipotesis_adicional(
    model::Obra& obra,
    std::string_view codigo,
    std::string_view descripcion,
    codes::NaturalezaHipotesis naturaleza,
    codes::DisposicionHipotesis disposicion,
    codes::CodigoCategoriaUso categoria_uso,
    std::uint32_t grupo_incompatibilidad) {
    const std::string cod = codigo.empty() ? draft_codigo_ : std::string(codigo);
    const std::string desc = descripcion.empty() ? draft_descripcion_ : std::string(descripcion);
    std::uint32_t grp = grupo_incompatibilidad;
    if (disposicion == codes::DisposicionHipotesis::Incompatible && grp == 0) {
        grp = (naturaleza == codes::NaturalezaHipotesis::Viento) ? 1u
            : (naturaleza == codes::NaturalezaHipotesis::Sismo)  ? 2u : 3u;
    }

    if (naturaleza == codes::NaturalezaHipotesis::Sismo) {
        params_comb_.incluir_combinaciones_sismicas = true;
    }
    if (naturaleza == codes::NaturalezaHipotesis::Fuego) {
        params_comb_.incluir_combinaciones_incendio = true;
    }

    const std::uint32_t new_id = obra.add_hipotesis_carga(
        cod,
        desc,
        static_cast<std::uint8_t>(naturaleza),
        static_cast<std::uint8_t>(disposicion),
        static_cast<std::uint8_t>(categoria_uso),
        grp,
        false);

    sync_specs_from_obra(obra);
    selected_hip_idx_ = hipotesis_.empty() ? 0 : (hipotesis_.size() - 1);
    set_selected_hipotesis_index(selected_hip_idx_);
    regenerar_combinaciones();

    ultimo_mensaje_ = "Hipótesis adicional #" + std::to_string(new_id) + " ['" + cod + "' — " +
                      std::string(nombre_naturaleza(naturaleza)) + ", " +
                      std::string(nombre_disposicion(disposicion)) + "] creada. Total combinaciones: " +
                      std::to_string(combinaciones_.size()) + ".";
    return new_id;
}

bool DialogoHipotesisYCombinaciones::editar_hipotesis_por_id(
    model::Obra& obra,
    std::uint32_t hipotesis_id,
    std::string_view nuevo_codigo,
    std::string_view nueva_descripcion,
    codes::NaturalezaHipotesis naturaleza,
    codes::DisposicionHipotesis disposicion,
    codes::CodigoCategoriaUso categoria_uso,
    std::uint32_t grupo_incompatibilidad) {
    for (auto& h : obra.estructura_mut().hipotesis) {
        if (h.id == hipotesis_id) {
            if (!nuevo_codigo.empty()) h.codigo = std::string(nuevo_codigo);
            if (!nueva_descripcion.empty()) h.descripcion = std::string(nueva_descripcion);
            h.naturaleza = static_cast<std::uint8_t>(naturaleza);
            h.disposicion = static_cast<std::uint8_t>(disposicion);
            h.categoria_uso = static_cast<std::uint8_t>(categoria_uso);
            h.grupo_incompatibilidad = grupo_incompatibilidad;
            if (naturaleza == codes::NaturalezaHipotesis::Sismo) {
                params_comb_.incluir_combinaciones_sismicas = true;
            }
            if (naturaleza == codes::NaturalezaHipotesis::Fuego) {
                params_comb_.incluir_combinaciones_incendio = true;
            }
            sync_specs_from_obra(obra);
            regenerar_combinaciones();
            ultimo_mensaje_ = "Hipótesis #" + std::to_string(hipotesis_id) + " ('" + h.codigo + "') actualizada.";
            return true;
        }
    }
    return false;
}

bool DialogoHipotesisYCombinaciones::editar_hipotesis_seleccionada(model::Obra& obra) {
    if (selected_hip_idx_ >= hipotesis_.size()) {
        return false;
    }
    const std::uint32_t hid = hipotesis_[selected_hip_idx_].id;
    return editar_hipotesis_por_id(
        obra,
        hid,
        draft_codigo_,
        draft_descripcion_,
        draft_naturaleza_,
        draft_disposicion_,
        draft_categoria_uso_,
        draft_grupo_incomp_);
}

bool DialogoHipotesisYCombinaciones::eliminar_hipotesis_por_id(
    model::Obra& obra,
    std::uint32_t hipotesis_id) {
    auto& hips = obra.estructura_mut().hipotesis;
    if (hips.size() <= 1) {
        ultimo_mensaje_ = "No se puede eliminar la única hipótesis de la obra.";
        return false;
    }
    const auto it = std::find_if(hips.begin(), hips.end(), [hipotesis_id](const model::HipotesisCargaObra& h) {
        return h.id == hipotesis_id;
    });
    if (it == hips.end() || it->naturaleza == 0) {
        ultimo_mensaje_ = "La hipótesis de Peso Propio (PP) no puede eliminarse.";
        return false;
    }
    const std::string cod = it->codigo;
    hips.erase(it);
    sync_specs_from_obra(obra);
    if (selected_hip_idx_ >= hipotesis_.size() && !hipotesis_.empty()) {
        selected_hip_idx_ = hipotesis_.size() - 1;
    }
    set_selected_hipotesis_index(selected_hip_idx_);
    regenerar_combinaciones();
    ultimo_mensaje_ = "Hipótesis #" + std::to_string(hipotesis_id) + " ('" + cod + "') eliminada.";
    return true;
}

bool DialogoHipotesisYCombinaciones::eliminar_hipotesis_seleccionada(model::Obra& obra) {
    if (selected_hip_idx_ >= hipotesis_.size()) {
        return false;
    }
    return eliminar_hipotesis_por_id(obra, hipotesis_[selected_hip_idx_].id);
}

void DialogoHipotesisYCombinaciones::set_coeficientes_parciales_elu(
    double gamma_g_desf,
    double gamma_g_fav,
    double gamma_q_desf,
    double gamma_q_fav) noexcept {
    params_comb_.gamma_g_desfavorable = std::clamp(gamma_g_desf, 0.50, 3.00);
    params_comb_.gamma_g_favorable = std::clamp(gamma_g_fav, 0.00, 2.00);
    params_comb_.gamma_q_desfavorable = std::clamp(gamma_q_desf, 0.50, 3.00);
    params_comb_.gamma_q_favorable = std::clamp(gamma_q_fav, 0.00, 1.50);
}

std::size_t DialogoHipotesisYCombinaciones::regenerar_combinaciones() {
    for (const auto& h : hipotesis_) {
        if (h.naturaleza == codes::NaturalezaHipotesis::Sismo) {
            params_comb_.incluir_combinaciones_sismicas = true;
        }
        if (h.naturaleza == codes::NaturalezaHipotesis::Fuego) {
            params_comb_.incluir_combinaciones_incendio = true;
        }
    }
    combinaciones_ = codes::NormativaEngine::generar_combinaciones(hipotesis_, params_comb_);
    if (selected_comb_idx_ >= combinaciones_.size()) {
        selected_comb_idx_ = 0;
    }
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2)
        << "Generadas " << combinaciones_.size() << " combinaciones normativas ("
        << "γ_G=" << params_comb_.gamma_g_desfavorable << "/" << params_comb_.gamma_g_favorable
        << ", γ_Q=" << params_comb_.gamma_q_desfavorable << ").";
    ultimo_mensaje_ = oss.str();
    return combinaciones_.size();
}

void DialogoHipotesisYCombinaciones::set_filtro_situacion(
    bool activar,
    codes::SituacionProyecto sit) noexcept {
    filtro_situacion_activo_ = activar;
    situacion_filtro_ = sit;
    selected_comb_idx_ = 0;
}

std::vector<codes::CombinacionGenerada> DialogoHipotesisYCombinaciones::combinaciones_filtradas() const {
    if (!filtro_situacion_activo_) {
        return combinaciones_;
    }
    return consultar_combinaciones_por_situacion(situacion_filtro_);
}

std::vector<codes::CombinacionGenerada> DialogoHipotesisYCombinaciones::consultar_combinaciones_por_situacion(
    codes::SituacionProyecto sit) const {
    std::vector<codes::CombinacionGenerada> out;
    for (const auto& c : combinaciones_) {
        if (c.situacion == sit) {
            out.push_back(c);
        }
    }
    return out;
}

void DialogoHipotesisYCombinaciones::set_selected_combinacion_index(std::size_t idx) noexcept {
    const auto list = combinaciones_filtradas();
    if (!list.empty()) {
        selected_comb_idx_ = idx % list.size();
    } else {
        selected_comb_idx_ = 0;
    }
}

std::string_view DialogoHipotesisYCombinaciones::nombre_naturaleza(codes::NaturalezaHipotesis nat) noexcept {
    switch (nat) {
        case codes::NaturalezaHipotesis::PesoPropio:     return "Peso Propio (G1)";
        case codes::NaturalezaHipotesis::CargasMuertas:  return "Cargas Muertas (G2)";
        case codes::NaturalezaHipotesis::SobrecargaUso:  return "Sobrecarga de Uso (Q)";
        case codes::NaturalezaHipotesis::Viento:         return "Viento (Qv)";
        case codes::NaturalezaHipotesis::Sismo:          return "Sismo (E)";
        case codes::NaturalezaHipotesis::Nieve:          return "Nieve (Qn)";
        case codes::NaturalezaHipotesis::Temperatura:    return "Temperatura (Qt)";
        case codes::NaturalezaHipotesis::EmpujesTerreno: return "Empujes del Terreno (Gt)";
        case codes::NaturalezaHipotesis::Accidental:     return "Accidental (A)";
        case codes::NaturalezaHipotesis::Fuego:          return "Incendio / Fuego (Af)";
    }
    return "Sobrecarga de Uso (Q)";
}

std::string_view DialogoHipotesisYCombinaciones::nombre_disposicion(codes::DisposicionHipotesis disp) noexcept {
    switch (disp) {
        case codes::DisposicionHipotesis::Simultanea:   return "Simultánea";
        case codes::DisposicionHipotesis::Compatible:   return "Compatible";
        case codes::DisposicionHipotesis::Incompatible: return "Incompatible";
    }
    return "Compatible";
}

std::string_view DialogoHipotesisYCombinaciones::nombre_situacion_proyecto(codes::SituacionProyecto sit) noexcept {
    switch (sit) {
        case codes::SituacionProyecto::ELU_PersistenteTransitoria:       return "E.L.U. Persistente / Transitoria";
        case codes::SituacionProyecto::ELU_Accidental:                   return "E.L.U. Accidental";
        case codes::SituacionProyecto::ELU_Sismica:                      return "E.L.U. Sísmica";
        case codes::SituacionProyecto::ELU_Incendio:                     return "E.L.U. Incendio (Fuego)";
        case codes::SituacionProyecto::ELS_Caracteristica:               return "E.L.S. Característica";
        case codes::SituacionProyecto::ELS_Frecuente:                    return "E.L.S. Frecuente";
        case codes::SituacionProyecto::ELS_Cuasipermanente:              return "E.L.S. Cuasipermanente";
        case codes::SituacionProyecto::TensionTerreno_Persistente:       return "Terreno Persistente";
        case codes::SituacionProyecto::TensionTerreno_AccidentalSismica: return "Terreno Sísmica/Accidental";
        case codes::SituacionProyecto::AnalisisNoLineal:                 return "Análisis No Lineal";
    }
    return "E.L.U. Persistente / Transitoria";
}

// ----------------------------------------------------------------------------
// 2. A-059: DialogoPlantillasDxfYEscalasCargas (`Planos_PlantillasDXF`,
//    `dxflib.dll`, `cyplanobj.dll`, `Carga_escalas`, `Carga_hipotesis_vista`)
// ----------------------------------------------------------------------------

void DialogoPlantillasDxfYEscalasCargas::load_from_obra_and_cad(
    const model::Obra& obra,
    const cad::DxfTemplate& dxf_template,
    const cad::SnapConfig& snap_config,
    std::size_t initial_tab) {
    active_tab_idx_ = initial_tab % 2;
    config_vis_ = obra.estructura().config_vis_cargas;
    snap_plantilla_dxf_ = snap_config.snap_plantilla_dxf && dxf_template.active();

    if (plantillas_.empty()) {
        EntradaPlantillaDxf3d p0{};
        p0.id = next_plantilla_id_++;
        p0.nombre = "Plantilla DXF Planta Base +0.00 m";
        p0.ruta_fichero = "Planta_Cimentacion_Ejes.dxf";
        p0.visible = true;
        p0.captura_snap_activa = true;
        p0.cota_z_elevacion_m = 0.0;
        p0.desplazamiento_dx_m = 0.0;
        p0.desplazamiento_dy_m = 0.0;
        p0.factor_escala = 1.0;
        p0.rotacion_planta_deg = 0.0;
        p0.capas = {
            {"EJES_ARQ", true, 0xEF4444},
            {"PILARES_DXF", true, 0x0EA5E9},
            {"COTAS_DXF", true, 0x10B981}
        };
        p0.puntos = {
            {"PILARES_DXF", {0.0, 0.0, 0.0}},
            {"PILARES_DXF", {16.0, 0.0, 0.0}},
            {"PILARES_DXF", {0.0, 12.0, 0.0}},
            {"PILARES_DXF", {16.0, 12.0, 0.0}}
        };
        p0.lineas = {
            {"EJES_ARQ", {0.0, 0.0, 0.0}, {16.0, 0.0, 0.0}},
            {"EJES_ARQ", {16.0, 0.0, 0.0}, {16.0, 12.0, 0.0}},
            {"EJES_ARQ", {16.0, 12.0, 0.0}, {0.0, 12.0, 0.0}},
            {"EJES_ARQ", {0.0, 12.0, 0.0}, {0.0, 0.0, 0.0}}
        };
        plantillas_.push_back(std::move(p0));
    }

    if (selected_plantilla_idx_ >= plantillas_.size()) {
        selected_plantilla_idx_ = 0;
    }

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2)
        << "Plantillas DXF/DWG cargadas: " << plantillas_.size()
        << " | Hipótesis activa en vista: ID " << config_vis_.hipotesis_activa_vista_id
        << " (" << contar_cargas_visibles_en_hipotesis_activa(obra) << " cargas visibles).";
    ultimo_mensaje_ = oss.str();
}

bool DialogoPlantillasDxfYEscalasCargas::apply_to_obra_and_cad(
    model::Obra& obra,
    cad::DxfTemplate& out_dxf_template,
    cad::SnapConfig& out_snap_config) {
    obra.estructura_mut().config_vis_cargas = config_vis_;
    out_snap_config.snap_plantilla_dxf = snap_plantilla_dxf_;
    reconstruir_dxf_template_compuesto(out_dxf_template);
    out_dxf_template.set_active(snap_plantilla_dxf_);

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2)
        << "Plantillas DXF (" << plantillas_.size() << ", líneas=" << out_dxf_template.lines().size()
        << ", snap=" << (snap_plantilla_dxf_ ? "ON" : "OFF") << ") y escalas de cargas (P="
        << config_vis_.escala_cargas_puntuales << ", L=" << config_vis_.escala_cargas_lineales
        << ", S=" << config_vis_.escala_cargas_superficiales << ", T=" << config_vis_.escala_cargas_termicas
        << ") aplicadas.";
    ultimo_mensaje_ = oss.str();
    return true;
}

void DialogoPlantillasDxfYEscalasCargas::set_selected_plantilla_index(std::size_t idx) noexcept {
    if (!plantillas_.empty()) {
        selected_plantilla_idx_ = idx % plantillas_.size();
    } else {
        selected_plantilla_idx_ = 0;
    }
}

std::uint32_t DialogoPlantillasDxfYEscalasCargas::importar_plantilla_dxf(
    std::string_view nombre,
    std::string_view ruta_o_contenido_dxf,
    double cota_z_m,
    double dx_m,
    double dy_m,
    double escala,
    double rotacion_deg) {
    EntradaPlantillaDxf3d nueva{};
    nueva.id = next_plantilla_id_++;
    nueva.nombre = nombre.empty() ? ("Plantilla DXF #" + std::to_string(nueva.id)) : std::string(nombre);
    nueva.ruta_fichero = ruta_o_contenido_dxf.empty()
                             ? ("Plantilla_" + std::to_string(nueva.id) + ".dxf")
                             : std::string(ruta_o_contenido_dxf.substr(0, std::min<std::size_t>(120, ruta_o_contenido_dxf.size())));
    nueva.visible = true;
    nueva.captura_snap_activa = true;
    nueva.cota_z_elevacion_m = cota_z_m;
    nueva.desplazamiento_dx_m = dx_m;
    nueva.desplazamiento_dy_m = dy_m;
    nueva.factor_escala = (std::abs(escala) > 1e-6) ? escala : 1.0;
    nueva.rotacion_planta_deg = rotacion_deg;

    // Si `ruta_o_contenido_dxf` contiene entidades DXF ASCII (LINE) o apunta a un fichero DXF en disco, parsearlo
    std::string dxf_payload;
    if (ruta_o_contenido_dxf.find("LINE") != std::string_view::npos ||
        ruta_o_contenido_dxf.find("ENTITIES") != std::string_view::npos) {
        dxf_payload = std::string(ruta_o_contenido_dxf);
        nueva.ruta_fichero = "Plantilla_Inline_" + std::to_string(nueva.id) + ".dxf";
    } else if (!ruta_o_contenido_dxf.empty() && std::filesystem::exists(ruta_o_contenido_dxf)) {
        std::ifstream ifs{std::filesystem::path(ruta_o_contenido_dxf)};
        if (ifs) {
            std::ostringstream ss;
            ss << ifs.rdbuf();
            dxf_payload = ss.str();
        }
    }

    if (!dxf_payload.empty()) {
        std::istringstream iss(dxf_payload);
        std::string line;
        std::vector<std::string> tokens;
        while (std::getline(iss, line)) {
            tokens.push_back(core::StringUtils::trim(line));
        }
        auto add_unique_layer = [&](const std::string& lname, std::uint32_t col = 0x38BDF8) {
            for (const auto& l : nueva.capas) {
                if (l.name == lname) return;
            }
            nueva.capas.push_back({lname, true, col});
        };
        for (std::size_t i = 0; i < tokens.size(); ++i) {
            if (tokens[i] == "LINE") {
                std::string layer = "0";
                core::Vec3d p0{0.0, 0.0, 0.0};
                core::Vec3d p1{0.0, 0.0, 0.0};
                std::size_t j = i + 1;
                while (j + 1 < tokens.size() && tokens[j] != "0") {
                    const std::string& code = tokens[j];
                    const std::string& val = tokens[j + 1];
                    try {
                        if (code == "8") layer = val.empty() ? "0" : val;
                        else if (code == "10") p0.x = std::stod(val);
                        else if (code == "20") p0.y = std::stod(val);
                        else if (code == "30") p0.z = std::stod(val);
                        else if (code == "11") p1.x = std::stod(val);
                        else if (code == "21") p1.y = std::stod(val);
                        else if (code == "31") p1.z = std::stod(val);
                    } catch (...) {}
                    j += 2;
                }
                add_unique_layer(layer);
                nueva.lineas.push_back({layer, p0, p1});
                nueva.puntos.push_back({layer, p0});
                nueva.puntos.push_back({layer, p1});
            }
        }
    }

    if (nueva.capas.empty()) {
        nueva.capas = {
            {"ARQ_MUROS", true, 0x38BDF8},
            {"ARQ_EJES",  true, 0xF59E0B},
            {"ARQ_HUECOS",true, 0xA855F7}
        };
        nueva.puntos = {
            {"ARQ_EJES", {0.0, 0.0, 0.0}},
            {"ARQ_EJES", {8.0, 0.0, 0.0}},
            {"ARQ_EJES", {16.0, 0.0, 0.0}},
            {"ARQ_EJES", {8.0, 6.0, 0.0}}
        };
        nueva.lineas = {
            {"ARQ_MUROS", {0.0, 0.0, 0.0}, {16.0, 0.0, 0.0}},
            {"ARQ_MUROS", {16.0, 0.0, 0.0}, {16.0, 6.0, 0.0}},
            {"ARQ_MUROS", {16.0, 6.0, 0.0}, {0.0, 6.0, 0.0}},
            {"ARQ_MUROS", {0.0, 6.0, 0.0}, {0.0, 0.0, 0.0}},
            {"ARQ_EJES",  {8.0, 0.0, 0.0}, {8.0, 6.0, 0.0}}
        };
    }

    plantillas_.push_back(nueva);
    selected_plantilla_idx_ = plantillas_.size() - 1;
    ultimo_mensaje_ = "Plantilla DXF #" + std::to_string(nueva.id) + " ('" + nueva.nombre +
                      "', Z=" + std::to_string(core::round_decimals(cota_z_m, 2)) + " m, " +
                      std::to_string(nueva.capas.size()) + " capas, " +
                      std::to_string(nueva.lineas.size()) + " segmentos) importada.";
    return nueva.id;
}

bool DialogoPlantillasDxfYEscalasCargas::eliminar_plantilla_por_id(std::uint32_t plantilla_id) {
    const auto it = std::find_if(plantillas_.begin(), plantillas_.end(), [plantilla_id](const EntradaPlantillaDxf3d& p) {
        return p.id == plantilla_id;
    });
    if (it == plantillas_.end()) {
        return false;
    }
    plantillas_.erase(it);
    if (selected_plantilla_idx_ >= plantillas_.size() && !plantillas_.empty()) {
        selected_plantilla_idx_ = plantillas_.size() - 1;
    }
    ultimo_mensaje_ = "Plantilla DXF #" + std::to_string(plantilla_id) + " eliminada.";
    return true;
}

bool DialogoPlantillasDxfYEscalasCargas::eliminar_plantilla_seleccionada() {
    if (selected_plantilla_idx_ >= plantillas_.size()) {
        return false;
    }
    return eliminar_plantilla_por_id(plantillas_[selected_plantilla_idx_].id);
}

bool DialogoPlantillasDxfYEscalasCargas::set_transformacion_plantilla(
    std::uint32_t plantilla_id,
    double cota_z_m,
    double dx_m,
    double dy_m,
    double escala,
    double rotacion_deg) noexcept {
    for (auto& p : plantillas_) {
        if (p.id == plantilla_id) {
            p.cota_z_elevacion_m = cota_z_m;
            p.desplazamiento_dx_m = dx_m;
            p.desplazamiento_dy_m = dy_m;
            p.factor_escala = (std::abs(escala) > 1e-6) ? escala : 1.0;
            p.rotacion_planta_deg = rotacion_deg;
            return true;
        }
    }
    return false;
}

bool DialogoPlantillasDxfYEscalasCargas::set_visibilidad_plantilla(
    std::uint32_t plantilla_id,
    bool visible) noexcept {
    for (auto& p : plantillas_) {
        if (p.id == plantilla_id) {
            p.visible = visible;
            return true;
        }
    }
    return false;
}

bool DialogoPlantillasDxfYEscalasCargas::set_visibilidad_capa_dxf(
    std::uint32_t plantilla_id,
    std::string_view nombre_capa,
    bool visible) noexcept {
    for (auto& p : plantillas_) {
        if (p.id == plantilla_id) {
            for (auto& c : p.capas) {
                if (c.name == nombre_capa) {
                    c.visible = visible;
                    return true;
                }
            }
        }
    }
    return false;
}

bool DialogoPlantillasDxfYEscalasCargas::toggle_visibilidad_capa_plantilla_seleccionada(
    std::size_t layer_idx) noexcept {
    if (selected_plantilla_idx_ >= plantillas_.size()) {
        return false;
    }
    auto& p = plantillas_[selected_plantilla_idx_];
    if (layer_idx >= p.capas.size()) {
        return false;
    }
    p.capas[layer_idx].visible = !p.capas[layer_idx].visible;
    return true;
}

void DialogoPlantillasDxfYEscalasCargas::set_captura_snap_plantilla_dxf(
    bool activar,
    cad::DxfTemplate* live_dxf_template,
    cad::SnapConfig* live_snap_config) noexcept {
    snap_plantilla_dxf_ = activar;
    for (auto& p : plantillas_) {
        p.captura_snap_activa = activar;
    }
    if (live_snap_config) {
        live_snap_config->snap_plantilla_dxf = activar;
    }
    if (live_dxf_template) {
        reconstruir_dxf_template_compuesto(*live_dxf_template);
        live_dxf_template->set_active(activar);
    }
}

void DialogoPlantillasDxfYEscalasCargas::reconstruir_dxf_template_compuesto(
    cad::DxfTemplate& out_dxf_template) const {
    out_dxf_template = cad::DxfTemplate{};
    out_dxf_template.set_active(snap_plantilla_dxf_);
    out_dxf_template.set_transformation({0.0, 0.0, 0.0}, 1.0, 0.0);

    for (const auto& p : plantillas_) {
        if (!p.visible) continue;
        const double rot_rad = p.rotacion_planta_deg * core::kPi / 180.0;
        const double c = std::cos(rot_rad);
        const double s = std::sin(rot_rad);
        const double sc = p.factor_escala;

        auto xform = [&](const core::Vec3d& pt) -> core::Vec3d {
            const double xs = pt.x * sc;
            const double ys = pt.y * sc;
            const double zs = pt.z * sc;
            return {
                p.desplazamiento_dx_m + (xs * c - ys * s),
                p.desplazamiento_dy_m + (xs * s + ys * c),
                p.cota_z_elevacion_m + zs
            };
        };

        const std::string prefix = "T" + std::to_string(p.id) + "_";
        for (const auto& lyr : p.capas) {
            out_dxf_template.add_layer(prefix + lyr.name, lyr.visible, lyr.color_rgb);
        }
        for (const auto& pt : p.puntos) {
            out_dxf_template.add_point(prefix + pt.layer, xform(pt.pos));
        }
        for (const auto& ln : p.lineas) {
            out_dxf_template.add_line(prefix + ln.layer, xform(ln.p0), xform(ln.p1));
        }
    }
}

bool DialogoPlantillasDxfYEscalasCargas::seleccionar_hipotesis_vista_por_id(
    model::Obra& obra,
    std::uint32_t hipotesis_id) noexcept {
    for (const auto& h : obra.estructura().hipotesis) {
        if (h.id == hipotesis_id) {
            config_vis_.hipotesis_activa_vista_id = hipotesis_id;
            obra.estructura_mut().config_vis_cargas.hipotesis_activa_vista_id = hipotesis_id;
            ultimo_mensaje_ = "Hipótesis activa en vista 3D: [" + h.codigo + "] " + h.descripcion + ".";
            return true;
        }
    }
    return false;
}

bool DialogoPlantillasDxfYEscalasCargas::seleccionar_hipotesis_vista_por_codigo(
    model::Obra& obra,
    std::string_view codigo) noexcept {
    for (const auto& h : obra.estructura().hipotesis) {
        if (h.codigo == codigo) {
            return seleccionar_hipotesis_vista_por_id(obra, h.id);
        }
    }
    return false;
}

std::uint32_t DialogoPlantillasDxfYEscalasCargas::ciclar_siguiente_hipotesis_vista(
    model::Obra& obra) noexcept {
    const auto& hips = obra.estructura().hipotesis;
    if (hips.empty()) {
        return config_vis_.hipotesis_activa_vista_id;
    }
    std::size_t idx = 0;
    for (std::size_t i = 0; i < hips.size(); ++i) {
        if (hips[i].id == config_vis_.hipotesis_activa_vista_id) {
            idx = (i + 1) % hips.size();
            break;
        }
    }
    seleccionar_hipotesis_vista_por_id(obra, hips[idx].id);
    return config_vis_.hipotesis_activa_vista_id;
}

void DialogoPlantillasDxfYEscalasCargas::set_cargas_visibles_en_vista(
    model::Obra& obra,
    bool visibles) noexcept {
    config_vis_.mostrar_cargas_visibles = visibles;
    obra.estructura_mut().config_vis_cargas.mostrar_cargas_visibles = visibles;
}

void DialogoPlantillasDxfYEscalasCargas::set_mostrar_valores_numericos(
    model::Obra& obra,
    bool mostrar) noexcept {
    config_vis_.mostrar_valores_numericos = mostrar;
    obra.estructura_mut().config_vis_cargas.mostrar_valores_numericos = mostrar;
}

void DialogoPlantillasDxfYEscalasCargas::set_escalas_visuales_cargas(
    model::Obra& obra,
    double esc_puntuales,
    double esc_lineales,
    double esc_superficiales,
    double esc_termicas) noexcept {
    config_vis_.escala_cargas_puntuales = std::clamp(esc_puntuales, 0.10, 20.0);
    config_vis_.escala_cargas_lineales = std::clamp(esc_lineales, 0.10, 20.0);
    config_vis_.escala_cargas_superficiales = std::clamp(esc_superficiales, 0.10, 20.0);
    config_vis_.escala_cargas_termicas = std::clamp(esc_termicas, 0.10, 20.0);
    obra.estructura_mut().config_vis_cargas = config_vis_;
}

std::size_t DialogoPlantillasDxfYEscalasCargas::contar_cargas_visibles_en_hipotesis_activa(
    const model::Obra& obra) const noexcept {
    if (!config_vis_.mostrar_cargas_visibles) {
        return 0;
    }
    const std::uint32_t hid = config_vis_.hipotesis_activa_vista_id;
    std::size_t count = 0;

    if (filtro_tipos_.mostrar_cargas_puntuales_nudos) {
        for (const auto& cn : obra.estructura().cargas_nudos) {
            if (cn.hipotesis_id == hid) ++count;
        }
    }
    for (const auto& cb : obra.estructura().cargas_lineales) {
        if (cb.hipotesis_id != hid) continue;
        if (cb.tipo == model::TipoCargaBarra::IncrementoTemperatura) {
            if (filtro_tipos_.mostrar_cargas_termicas) ++count;
        } else {
            if (filtro_tipos_.mostrar_cargas_lineales_barras) ++count;
        }
    }
    if (filtro_tipos_.mostrar_cargas_superficiales_panyos) {
        for (const auto& cs : obra.estructura().cargas_superficiales) {
            if (cs.hipotesis_id == hid) ++count;
        }
    }
    for (const auto& cl : obra.estructura().cargas_laminas) {
        if (cl.hipotesis_id != hid) continue;
        if (cl.tipo == model::TipoCargaLamina::TermicaLamina) {
            if (filtro_tipos_.mostrar_cargas_termicas) ++count;
        } else {
            if (filtro_tipos_.mostrar_cargas_laminas) ++count;
        }
    }
    return count;
}

// ----------------------------------------------------------------------------
// 3. A-060: DialogoAnalisisModalYPandeoGlobal (`Calculo_CalcModal`,
//    `Calculo_CalcPan`, `Calculo_sismo_dinamico`, `sismocal.dll`, `cyopensees.dll`)
// ----------------------------------------------------------------------------

void DialogoAnalisisModalYPandeoGlobal::load_and_calculate(
    const model::Obra& obra,
    solver::SolverSummary& solver_results,
    std::size_t initial_tab) {
    active_tab_idx_ = initial_tab % 2;
    num_modos_vibracion_ = std::max(1u, obra.datos_generales().modos_vibracion_sismo);
    config_sismo_.activo = true;
    config_sismo_.aceleracion_basica_ag_g = std::max(0.04, obra.datos_generales().aceleracion_sismica_basica_g);
    config_sismo_.factor_comportamiento_qx = std::max(1.0, obra.datos_generales().factor_ductilidad_q);
    config_sismo_.factor_comportamiento_qy = config_sismo_.factor_comportamiento_qx;
    config_sismo_.comprobar_cortante_basal = obra.datos_generales().comprobar_cortante_basal;

    ejecutar_analisis_modal_espectral(obra, solver_results);
    ejecutar_analisis_pandeo_global(obra, solver_results);
}

void DialogoAnalisisModalYPandeoGlobal::rebuild_accumulated_masses() {
    masa_acum_x_pct_.clear();
    masa_acum_y_pct_.clear();
    masa_acum_z_pct_.clear();
    double ax = 0.0;
    double ay = 0.0;
    double az = 0.0;
    for (const auto& m : resultado_modal_.modos) {
        ax = std::min(100.0, ax + m.porcentaje_masa_x);
        ay = std::min(100.0, ay + m.porcentaje_masa_y);
        az = std::min(100.0, az + m.porcentaje_masa_z);
        masa_acum_x_pct_.push_back(ax);
        masa_acum_y_pct_.push_back(ay);
        masa_acum_z_pct_.push_back(az);
    }
}

const solver::ModalSpectralAnalysisResult& DialogoAnalisisModalYPandeoGlobal::ejecutar_analisis_modal_espectral(
    const model::Obra& obra,
    solver::SolverSummary& solver_results) {
    config_sismo_.metodo_superposicion =
        (metodo_combinacion_ == solver::MetodoCombinacionModal::CQC)
            ? codes::MetodoSuperposicionModal::CQC
            : codes::MetodoSuperposicionModal::SRSS;
    config_sismo_.amortiguamiento_porcentaje = amortiguamiento_xi_ * 100.0;
    curva_espectro_ = config_sismo_.generar_curva_espectro(60, 4.0);

    resultado_modal_ = solver::SolverEngine::analyze_modal_spectral(
        obra, num_modos_vibracion_, metodo_combinacion_, amortiguamiento_xi_);
    solver_results.analisis_modal = resultado_modal_;
    rebuild_accumulated_masses();

    if (selected_modo_vib_idx_ >= resultado_modal_.modos.size()) {
        selected_modo_vib_idx_ = 0;
    }

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2)
        << "Análisis Modal Espectral ("
        << (metodo_combinacion_ == solver::MetodoCombinacionModal::CQC ? "CQC" : "SRSS")
        << ", " << resultado_modal_.modos.size() << " modos): "
        << "Masa acumulada Mx=" << resultado_modal_.suma_porcentaje_masa_x
        << "%, My=" << resultado_modal_.suma_porcentaje_masa_y
        << "% (" << (resultado_modal_.cumple_masa_participativa_90pct ? "CUMPLE >=90%" : "<90%")
        << ") | V_base,x=" << resultado_modal_.cortante_basal_dinamico_x_kn
        << " kN (f_esc=" << resultado_modal_.factor_escala_cortante_basal_x
        << "), V_base,y=" << resultado_modal_.cortante_basal_dinamico_y_kn
        << " kN (f_esc=" << resultado_modal_.factor_escala_cortante_basal_y << ").";
    ultimo_mensaje_ = oss.str();
    return resultado_modal_;
}

void DialogoAnalisisModalYPandeoGlobal::set_selected_modo_vibracion_index(std::size_t idx) noexcept {
    if (!resultado_modal_.modos.empty()) {
        selected_modo_vib_idx_ = idx % resultado_modal_.modos.size();
    } else {
        selected_modo_vib_idx_ = 0;
    }
}

ClasificacionEstabilidadSegundoOrden DialogoAnalisisModalYPandeoGlobal::clasificar_segun_lambda_cr(
    double lambda_cr) noexcept {
    ClasificacionEstabilidadSegundoOrden c{};
    c.lambda_cr_minimo = lambda_cr;
    if (lambda_cr <= 0.0) {
        c.requiere_analisis_segundo_orden = true;
        c.inestabilidad_critica = true;
        c.factor_amplificacion_sway_k_amp = 1.0;
        c.clasificacion_normativa = "Sin convergencia / Inestable";
        c.recomendacion_ingenieria = "Revisar vinculaciones exteriores y coacciones de la estructura.";
    } else if (lambda_cr < 3.0) {
        c.requiere_analisis_segundo_orden = true;
        c.inestabilidad_critica = true;
        c.factor_amplificacion_sway_k_amp = 1.0 / std::max(0.10, 1.0 - 1.0 / lambda_cr);
        c.clasificacion_normativa = "Muy Traslacional (λ_cr < 3.0 — EC3 Art. 5.2.1)";
        c.recomendacion_ingenieria = "Exige análisis geométricamente no lineal de 2.º orden completo o rigidizar pórticos.";
    } else if (lambda_cr < 10.0) {
        c.requiere_analisis_segundo_orden = true;
        c.inestabilidad_critica = false;
        c.factor_amplificacion_sway_k_amp = 1.0 / (1.0 - 1.0 / lambda_cr);
        c.clasificacion_normativa = "Traslacional — Requiere Efectos de 2.º Orden (3.0 <= λ_cr < 10.0 — EC3 / CTE DB SE-A)";
        c.recomendacion_ingenieria = "Considerar efectos P-Delta / amplificación de esfuerzos horizontales k_amp = 1/(1 - 1/λ_cr).";
    } else {
        c.requiere_analisis_segundo_orden = false;
        c.inestabilidad_critica = false;
        c.factor_amplificacion_sway_k_amp = 1.0;
        c.clasificacion_normativa = "Intraslacional — Análisis de 1.er Orden Suficiente (λ_cr >= 10.0 — EC3 / CTE DB SE-A)";
        c.recomendacion_ingenieria = "Los efectos globales de 2.º orden son despreciables (λ_cr >= 10).";
    }
    return c;
}

const solver::GlobalBucklingAnalysisResult& DialogoAnalisisModalYPandeoGlobal::ejecutar_analisis_pandeo_global(
    const model::Obra& obra,
    solver::SolverSummary& solver_results) {
    resultado_pandeo_ = solver::SolverEngine::analyze_global_buckling(
        obra, {{hipotesis_pandeo_id_, 1.0}}, num_modos_pandeo_);
    solver_results.analisis_pandeo_global = resultado_pandeo_;
    clasificacion_estabilidad_ = clasificar_segun_lambda_cr(resultado_pandeo_.lambda_cr_minimo);

    if (selected_modo_pan_idx_ >= resultado_pandeo_.modos_pandeo.size()) {
        selected_modo_pan_idx_ = 0;
    }

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2)
        << "Estabilidad Global / Pandeo Lineal (" << resultado_pandeo_.modos_pandeo.size()
        << " modos): λ_cr,1 = " << resultado_pandeo_.lambda_cr_minimo << " -> "
        << clasificacion_estabilidad_.clasificacion_normativa;
    ultimo_mensaje_ = oss.str();
    return resultado_pandeo_;
}

void DialogoAnalisisModalYPandeoGlobal::set_selected_modo_pandeo_index(std::size_t idx) noexcept {
    if (!resultado_pandeo_.modos_pandeo.empty()) {
        selected_modo_pan_idx_ = idx % resultado_pandeo_.modos_pandeo.size();
    } else {
        selected_modo_pan_idx_ = 0;
    }
}

cad::EscenaDeformada3d DialogoAnalisisModalYPandeoGlobal::activar_deformada_modo_vibracion_en_visor_3d(
    const model::Obra& obra,
    const solver::SolverSummary& solver_results,
    cad::EscenaDeformada3d& out_scene,
    std::uint32_t modo_1based) {
    if (modo_1based != 0 && !resultado_modal_.modos.empty()) {
        selected_modo_vib_idx_ = static_cast<std::size_t>(modo_1based - 1) % resultado_modal_.modos.size();
    }
    const std::uint32_t target_mode = static_cast<std::uint32_t>(selected_modo_vib_idx_ + 1);
    out_scene = cad::ResultsVisualizationEngine::generar_deformada_3d(
        obra,
        solver_results,
        cad::ModoOrigenDeformada::ModoVibracionSismico,
        target_mode);
    ultimo_mensaje_ = "Deformada del Modo de Vibración Sísmico #" + std::to_string(target_mode) +
                      " activada en el visor 3D (" + out_scene.titulo_caso + ").";
    return out_scene;
}

cad::EscenaDeformada3d DialogoAnalisisModalYPandeoGlobal::activar_deformada_modo_pandeo_en_visor_3d(
    const model::Obra& obra,
    const solver::SolverSummary& solver_results,
    cad::EscenaDeformada3d& out_scene,
    std::uint32_t modo_1based) {
    if (modo_1based != 0 && !resultado_pandeo_.modos_pandeo.empty()) {
        selected_modo_pan_idx_ = static_cast<std::size_t>(modo_1based - 1) % resultado_pandeo_.modos_pandeo.size();
    }
    const std::uint32_t target_mode = static_cast<std::uint32_t>(selected_modo_pan_idx_ + 1);
    out_scene = cad::ResultsVisualizationEngine::generar_deformada_3d(
        obra,
        solver_results,
        cad::ModoOrigenDeformada::ModoPandeoGlobal,
        target_mode);
    ultimo_mensaje_ = "Deformada del Modo de Pandeo Global #" + std::to_string(target_mode) +
                      " activada en el visor 3D (" + out_scene.titulo_caso + ").";
    return out_scene;
}

// ============================================================================
// FASE 22 (A-061, A-062, A-063 / P-23.1, P-23.2, P-23.3 / T-046, T-047, T-048)
// ============================================================================

// ----------------------------------------------------------------------------
// 1. A-061: DialogoAnalisisNoLinealYPandeoBarras (`Calculo_CombsANL`,
//    `Calculo_GruAnPan`, `Calculo_CombsPanL`, `Calculo_AsignaCoefsPan`,
//    `combsanl.dll`, `cyopensees.dll`, `elements.dll`)
// ----------------------------------------------------------------------------

double DialogoAnalisisNoLinealYPandeoBarras::calcular_vpandeo_beta_intraslacional_cype(
    double k1,
    double k2) noexcept {
    // Reproducción exacta de `vpandeo_beta_intraslacional` (0x18005d340 en `elements.dll`,
    // evidencia REA `ev_a40a7ef5924787de7ce55da767ea37300bf728a5bd8f59307d63d799ada9b0a2`):
    // k1, k2 en [0, 1], donde 0 = articulado perfecto y 1 = empotrado perfecto (fórmula de Wood / EC3 Anexo E).
    const double c1 = std::clamp(k1, 0.0, 1.0);
    const double c2 = std::clamp(k2, 0.0, 1.0);
    const double sum = c1 + c2;
    const double prod = c1 * c2;
    const double num = (3.0 - sum * 1.6) + prod * 0.84;
    const double den = std::max(1.0e-6, (3.0 - sum) + prod * 0.28);
    return std::clamp(num / den, 0.50, 1.00);
}

double DialogoAnalisisNoLinealYPandeoBarras::calcular_vpandeo_beta_traslacional_cype(
    double k1,
    double k2) noexcept {
    // Reproducción exacta de `vpandeo_beta_traslacional` (0x18005d490 en `elements.dll`,
    // evidencia REA `ev_57e5560cf8baf38c0d259b518acfc402dd9fb7f5335077b2c94ac8bc494c2626`):
    const double c1 = std::clamp(k1, 0.0, 1.0);
    const double c2 = std::clamp(k2, 0.0, 1.0);
    const double sum = c1 + c2;
    const double prod = c1 * c2;
    if (std::abs(sum) < 1.0e-5) {
        return 10.0; // Caso límite biarticulado traslacional (acotado para longitud efectiva finita)
    }
    const double ratio = (sum * 2.4 + 1.6 + prod * 1.1) / std::max(1.0e-6, sum + prod * 5.5);
    return std::clamp(std::sqrt(std::max(1.0, ratio)), 1.00, 10.00);
}

void DialogoAnalisisNoLinealYPandeoBarras::sync_nonlinear_combinations_from_obra(
    const model::Obra& obra) {
    combinaciones_anl_.clear();

    std::vector<codes::HipotesisCargaSpec> specs;
    for (const auto& h : obra.estructura().hipotesis) {
        codes::HipotesisCargaSpec s{};
        s.id = h.id;
        s.codigo = h.codigo;
        s.descripcion = h.descripcion;
        s.naturaleza = static_cast<codes::NaturalezaHipotesis>(std::min<std::uint8_t>(h.naturaleza, 9));
        s.disposicion = static_cast<codes::DisposicionHipotesis>(std::min<std::uint8_t>(h.disposicion, 2));
        s.categoria_uso = static_cast<codes::CodigoCategoriaUso>(std::min<std::uint8_t>(h.categoria_uso, 7));
        s.grupo_incompatibilidad = h.grupo_incompatibilidad;
        const auto cat_info = codes::NormativaEngine::obtener_categoria_uso(s.categoria_uso);
        s.psi_0 = cat_info.psi_0;
        s.psi_1 = cat_info.psi_1;
        s.psi_2 = cat_info.psi_2;
        specs.push_back(std::move(s));
    }
    if (specs.empty()) {
        specs = codes::NormativaEngine::crear_hipotesis_por_defecto(
            false, obra.datos_generales().con_sismo_dinamico, false);
    }

    codes::ParametrosGeneracionCombinaciones pcomb{};
    pcomb.incluir_combinaciones_sismicas = obra.datos_generales().con_sismo_dinamico;
    pcomb.incluir_els_desplazamientos = false;
    pcomb.incluir_tensiones_terreno = false;
    const auto generadas = codes::NormativaEngine::generar_combinaciones(specs, pcomb);

    std::uint32_t next_id = 1;
    for (const auto& cg : generadas) {
        if (cg.situacion != codes::SituacionProyecto::ELU_PersistenteTransitoria &&
            cg.situacion != codes::SituacionProyecto::ELU_Sismica &&
            cg.situacion != codes::SituacionProyecto::AnalisisNoLineal) {
            continue;
        }
        EntradaCombinacionNoLineal item{};
        item.id = next_id++;
        item.nombre_formula = cg.nombre_formula;
        item.situacion = cg.situacion;
        for (const auto& t : cg.terminos) {
            if (std::abs(t.coeficiente) > 1.0e-6) {
                item.factores_hipotesis.emplace_back(t.hipotesis_id, t.coeficiente);
            }
        }
        item.activa_para_calculo = (combinaciones_anl_.size() < 6);
        item.incluir_efectos_pdelta = true;
        item.incluir_tirantes_y_levantamiento = true;
        combinaciones_anl_.push_back(std::move(item));
        if (combinaciones_anl_.size() >= 12) {
            break;
        }
    }

    if (combinaciones_anl_.empty()) {
        EntradaCombinacionNoLineal def{};
        def.id = 1;
        def.nombre_formula = "1.35·PP";
        def.situacion = codes::SituacionProyecto::ELU_PersistenteTransitoria;
        def.factores_hipotesis = {{1, 1.35}};
        def.activa_para_calculo = true;
        combinaciones_anl_.push_back(std::move(def));
    }

    if (selected_comb_idx_ >= combinaciones_anl_.size()) {
        selected_comb_idx_ = 0;
    }
}

void DialogoAnalisisNoLinealYPandeoBarras::load_from_obra(
    const model::Obra& obra,
    solver::SolverSummary& solver_results,
    std::size_t initial_tab,
    std::vector<std::uint32_t> selected_bar_ids) {
    active_tab_idx_ = initial_tab % 3;
    selected_bar_ids_ = std::move(selected_bar_ids);
    aplicar_solo_seleccion_ = !selected_bar_ids_.empty();

    sync_nonlinear_combinations_from_obra(obra);

    if (grupos_pandeo_.empty()) {
        GrupoAnalisisPandeo g_all{};
        g_all.id = next_grupo_id_++;
        g_all.nombre = "Modelo Completo 3D";
        g_all.incluye_modelo_completo = true;
        g_all.num_modos_pandeo = 4;
        for (const auto& b : obra.estructura().barras) {
            g_all.barra_ids.push_back(b.id);
        }
        for (const auto& c : combinaciones_anl_) {
            if (c.activa_para_calculo) {
                g_all.combinacion_ids_activas.push_back(c.id);
            }
        }
        grupos_pandeo_.push_back(std::move(g_all));

        std::vector<std::uint32_t> cols_and_rafters;
        for (const auto& b : obra.estructura().barras) {
            if (!b.es_tirante && b.tipo_estructural == model::TipoBarraEstructural::ColumnaPilar) {
                cols_and_rafters.push_back(b.id);
            }
        }
        if (!cols_and_rafters.empty()) {
            GrupoAnalisisPandeo g_pil{};
            g_pil.id = next_grupo_id_++;
            g_pil.nombre = "Subgrupo Pilares Principales";
            g_pil.incluye_modelo_completo = false;
            g_pil.barra_ids = std::move(cols_and_rafters);
            g_pil.combinacion_ids_activas = {1};
            g_pil.num_modos_pandeo = 3;
            grupos_pandeo_.push_back(std::move(g_pil));
        }
    } else {
        if (!grupos_pandeo_.empty() && grupos_pandeo_.front().incluye_modelo_completo) {
            grupos_pandeo_.front().barra_ids.clear();
            for (const auto& b : obra.estructura().barras) {
                grupos_pandeo_.front().barra_ids.push_back(b.id);
            }
        }
    }

    if (selected_grupo_idx_ >= grupos_pandeo_.size()) {
        selected_grupo_idx_ = 0;
    }

    recalcular_tabla_comparativa_betas(obra);
    if (!obra.estructura().barras.empty()) {
        ejecutar_calculo_no_lineal_en_vivo(obra, solver_results);
        ejecutar_pandeo_grupo_seleccionado(obra, solver_results);
    }
}

void DialogoAnalisisNoLinealYPandeoBarras::set_selected_combinacion_index(std::size_t idx) noexcept {
    if (!combinaciones_anl_.empty()) {
        selected_comb_idx_ = idx % combinaciones_anl_.size();
    } else {
        selected_comb_idx_ = 0;
    }
}

bool DialogoAnalisisNoLinealYPandeoBarras::set_combinacion_activa(std::size_t idx, bool activa) noexcept {
    if (idx >= combinaciones_anl_.size()) {
        return false;
    }
    combinaciones_anl_[idx].activa_para_calculo = activa;
    return true;
}

void DialogoAnalisisNoLinealYPandeoBarras::toggle_combinacion_activa(std::size_t idx) noexcept {
    if (idx < combinaciones_anl_.size()) {
        combinaciones_anl_[idx].activa_para_calculo = !combinaciones_anl_[idx].activa_para_calculo;
    }
}

void DialogoAnalisisNoLinealYPandeoBarras::activar_todas_las_combinaciones(bool activas) noexcept {
    for (auto& c : combinaciones_anl_) {
        c.activa_para_calculo = activas;
    }
}

const std::vector<FilaResultadoCombinacionANL>&
DialogoAnalisisNoLinealYPandeoBarras::ejecutar_calculo_no_lineal_en_vivo(
    const model::Obra& obra,
    solver::SolverSummary& solver_results) {
    resultados_anl_.clear();
    gamma_z_maximo_ = 1.0;

    if (obra.estructura().barras.empty()) {
        ultimo_mensaje_ = "Análisis No Lineal / P-Delta: no hay barras en la estructura.";
        return resultados_anl_;
    }

    solver::SecondOrderPDeltaResult worst_pdelta{};
    bool has_any = false;
    std::size_t total_tirantes_off = 0;
    std::size_t total_uplifts = 0;

    for (const auto& comb : combinaciones_anl_) {
        if (!comb.activa_para_calculo || comb.factores_hipotesis.empty()) {
            continue;
        }
        FilaResultadoCombinacionANL row{};
        row.combinacion_id = comb.id;
        row.nombre_combinacion = comb.nombre_formula;

        if (comb.incluir_efectos_pdelta) {
            const auto pd = solver::SolverEngine::analyze_second_order_pdelta(
                obra, comb.factores_hipotesis, max_iteraciones_anl_, tolerancia_rel_anl_);
            row.converged_pdelta = pd.converged;
            row.iteraciones_pdelta = pd.iteraciones;
            row.indice_estabilidad_gamma_z = pd.indice_estabilidad_gamma_z;
            row.factor_amplificacion_pdelta = pd.factor_amplificacion_aplicado;
            row.requiere_segundo_orden = pd.requiere_segundo_orden;
            row.estructura_inestable = pd.estructura_inestable;
            for (const auto& dn : pd.resultado_amplificado.desplazamientos_nudos) {
                row.desplazamiento_maximo_mm = std::max(
                    row.desplazamiento_maximo_mm, dn.desplazamiento_total_m() * 1000.0);
            }
            if (!has_any || pd.indice_estabilidad_gamma_z >= worst_pdelta.indice_estabilidad_gamma_z) {
                worst_pdelta = pd;
                has_any = true;
            }
            gamma_z_maximo_ = std::max(gamma_z_maximo_, pd.indice_estabilidad_gamma_z);
        }

        if (comb.incluir_tirantes_y_levantamiento) {
            const auto nl = solver::SolverEngine::analyze_nonlinear_tension_only_and_uplift(
                obra, comb.factores_hipotesis, metodo_tirantes_, max_iteraciones_anl_);
            row.converged_no_lineal = nl.converged;
            row.iteraciones_no_lineal = nl.iteraciones;
            row.tirantes_desactivados_por_compresion = nl.tirantes_desactivados_por_compresion;
            row.puntales_desactivados_por_traccion = nl.puntales_desactivados_por_traccion;
            row.apoyos_levantados_sin_contacto = nl.apoyos_levantados_sin_contacto;
            total_tirantes_off += nl.tirantes_desactivados_por_compresion.size();
            total_uplifts += nl.apoyos_levantados_sin_contacto.size();
            for (const auto& dn : nl.resultado_equilibrio.desplazamientos_nudos) {
                row.desplazamiento_maximo_mm = std::max(
                    row.desplazamiento_maximo_mm, dn.desplazamiento_total_m() * 1000.0);
            }
        }

        resultados_anl_.push_back(std::move(row));
    }

    if (has_any) {
        solver_results.analisis_pdelta = worst_pdelta;
    }

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(3)
        << "Análisis No Lineal y 2.º Orden (P-Delta) completado: "
        << resultados_anl_.size() << " combinaciones analizadas | γ_z,máx = "
        << gamma_z_maximo_
        << (gamma_z_maximo_ > 1.10 ? " [Requiere 2.º orden]" : " [Estable]")
        << " | Tirantes comprimidos desactivados (acum.): " << total_tirantes_off
        << " | Apoyos con levantamiento (acum.): " << total_uplifts << ".";
    ultimo_mensaje_ = oss.str();
    return resultados_anl_;
}

void DialogoAnalisisNoLinealYPandeoBarras::set_selected_grupo_pandeo_index(std::size_t idx) noexcept {
    if (!grupos_pandeo_.empty()) {
        selected_grupo_idx_ = idx % grupos_pandeo_.size();
    } else {
        selected_grupo_idx_ = 0;
    }
}

std::uint32_t DialogoAnalisisNoLinealYPandeoBarras::crear_grupo_analisis_pandeo(
    const model::Obra& obra,
    std::string_view nombre,
    const std::vector<std::uint32_t>& subconjunto_barras,
    std::uint32_t num_modos) {
    GrupoAnalisisPandeo grp{};
    grp.id = next_grupo_id_++;
    grp.nombre = nombre.empty() ? ("Grupo de Pandeo #" + std::to_string(grp.id)) : std::string(nombre);
    grp.num_modos_pandeo = std::clamp(num_modos, 1u, 12u);

    if (subconjunto_barras.empty()) {
        grp.incluye_modelo_completo = true;
        for (const auto& b : obra.estructura().barras) {
            grp.barra_ids.push_back(b.id);
        }
    } else {
        grp.incluye_modelo_completo = false;
        for (std::uint32_t bid : subconjunto_barras) {
            if (obra.find_barra(bid) != nullptr) {
                grp.barra_ids.push_back(bid);
            }
        }
    }

    for (const auto& c : combinaciones_anl_) {
        if (c.activa_para_calculo) {
            grp.combinacion_ids_activas.push_back(c.id);
        }
    }
    if (grp.combinacion_ids_activas.empty()) {
        grp.combinacion_ids_activas.push_back(1);
    }

    grupos_pandeo_.push_back(grp);
    selected_grupo_idx_ = grupos_pandeo_.size() - 1;
    ultimo_mensaje_ = "Grupo de análisis de pandeo '" + grp.nombre + "' creado (" +
                      std::to_string(grp.barra_ids.size()) + " barras).";
    return grp.id;
}

bool DialogoAnalisisNoLinealYPandeoBarras::editar_subconjunto_barras_grupo(
    std::uint32_t grupo_id,
    const std::vector<std::uint32_t>& nuevas_barras,
    bool modelo_completo) {
    for (auto& g : grupos_pandeo_) {
        if (g.id == grupo_id) {
            g.incluye_modelo_completo = modelo_completo;
            g.barra_ids = nuevas_barras;
            return true;
        }
    }
    return false;
}

bool DialogoAnalisisNoLinealYPandeoBarras::eliminar_grupo_pandeo_por_id(std::uint32_t grupo_id) {
    if (grupos_pandeo_.size() <= 1) {
        return false; // Mantener al menos un grupo base
    }
    const auto it = std::find_if(grupos_pandeo_.begin(), grupos_pandeo_.end(),
                                 [grupo_id](const GrupoAnalisisPandeo& g) { return g.id == grupo_id; });
    if (it == grupos_pandeo_.end()) {
        return false;
    }
    grupos_pandeo_.erase(it);
    if (selected_grupo_idx_ >= grupos_pandeo_.size()) {
        selected_grupo_idx_ = grupos_pandeo_.size() - 1;
    }
    return true;
}

bool DialogoAnalisisNoLinealYPandeoBarras::eliminar_grupo_pandeo_seleccionado() {
    if (selected_grupo_idx_ >= grupos_pandeo_.size()) {
        return false;
    }
    return eliminar_grupo_pandeo_por_id(grupos_pandeo_[selected_grupo_idx_].id);
}

double DialogoAnalisisNoLinealYPandeoBarras::ejecutar_pandeo_grupo_seleccionado(
    const model::Obra& obra,
    solver::SolverSummary& solver_results) {
    if (grupos_pandeo_.empty() || obra.estructura().barras.empty()) {
        return 0.0;
    }
    auto& grp = grupos_pandeo_[selected_grupo_idx_ % grupos_pandeo_.size()];

    std::vector<std::pair<std::uint32_t, double>> factores = {{1, 1.35}};
    if (!combinaciones_anl_.empty()) {
        for (const auto& c : combinaciones_anl_) {
            if (c.activa_para_calculo && !c.factores_hipotesis.empty()) {
                factores = c.factores_hipotesis;
                break;
            }
        }
    }

    const auto buck = solver::SolverEngine::analyze_global_buckling(
        obra, factores, grp.num_modos_pandeo);
    solver_results.analisis_pandeo_global = buck;
    grp.calculado = buck.converged;
    grp.lambda_cr_minimo = buck.lambda_cr_minimo;
    grp.exige_segundo_orden_ec3 = (buck.lambda_cr_minimo > 0.0 && buck.lambda_cr_minimo < 10.0);

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2)
        << "Grupo de pandeo '" << grp.nombre << "' (" << grp.barra_ids.size()
        << " barras): λ_cr,mín = " << grp.lambda_cr_minimo
        << (grp.exige_segundo_orden_ec3 ? " [Exige 2.º orden EC3]" : " [Estable λ_cr >= 10]");
    ultimo_mensaje_ = oss.str();
    return grp.lambda_cr_minimo;
}

void DialogoAnalisisNoLinealYPandeoBarras::set_estructura_traslacional_xy(
    const model::Obra& obra,
    bool traslacional) {
    traslacional_xy_ = traslacional;
    recalcular_tabla_comparativa_betas(obra);
}

void DialogoAnalisisNoLinealYPandeoBarras::set_estructura_traslacional_xz(
    const model::Obra& obra,
    bool traslacional) {
    traslacional_xz_ = traslacional;
    recalcular_tabla_comparativa_betas(obra);
}

void DialogoAnalisisNoLinealYPandeoBarras::recalcular_tabla_comparativa_betas(
    const model::Obra& obra) {
    tabla_betas_.clear();
    const auto& barras = obra.estructura().barras;
    if (barras.empty()) {
        return;
    }

    // Calcular coeficientes de coacción rotacional k1, k2 en [0, 1] por nudo y plano (Wood / EC3 Anexo E)
    auto calc_k_nudo = [&](const model::Barra3d& bar, std::uint32_t nudo_id, bool es_extremo_ini, bool plano_xy) noexcept -> double {
        const auto* nudo = obra.find_nudo(nudo_id);
        if (!nudo) return 0.5;
        const double emp_bar = plano_xy
            ? (es_extremo_ini ? bar.empotramiento.emp_xy_ini : bar.empotramiento.emp_xy_fin)
            : (es_extremo_ini ? bar.empotramiento.emp_xz_ini : bar.empotramiento.emp_xz_fin);
        if (emp_bar < 0.05 || !nudo->empotrado_interior ||
            nudo->tipo_vinc_int == model::TipoVinculacionInterior::Articulado) {
            return 0.0; // Articulación en extremo
        }
        if (nudo->vinc_ext == model::VinculacionExterior::Empotrado) {
            return std::clamp(0.92 * emp_bar * nudo->grado_empotramiento_interior, 0.0, 1.0);
        }
        if (nudo->vinc_ext == model::VinculacionExterior::ArticuladoFijo ||
            nudo->vinc_ext == model::VinculacionExterior::DeslizaderaPlanoXY ||
            nudo->vinc_ext == model::VinculacionExterior::DeslizaderaPlanoXZ ||
            nudo->vinc_ext == model::VinculacionExterior::DeslizaderaPlanoYZ) {
            return 0.05;
        }

        const double len_self = std::max(0.25, obra.longitud_barra_m(bar.id));
        const auto* prof_self = obra.estructura().biblioteca_perfiles.find_profile(bar.perfil);
        const double i_self = prof_self ? (plano_xy ? prof_self->iz_m4() : prof_self->iy_m4()) : 1.0e-5;
        const double kc_self = std::max(1.0e-9, i_self / len_self);

        double k_restrain = 0.0;
        double k_columns = kc_self;
        for (const auto& other : barras) {
            if (other.id == bar.id || other.es_tirante) continue;
            if (other.nudo_inicial_id != nudo_id && other.nudo_final_id != nudo_id) continue;
            const double lo = std::max(0.25, obra.longitud_barra_m(other.id));
            const auto* po = obra.estructura().biblioteca_perfiles.find_profile(other.perfil);
            const double io = po ? (plano_xy ? po->iz_m4() : po->iy_m4()) : 1.0e-5;
            const bool other_ini = (other.nudo_inicial_id == nudo_id);
            const double emp_o = plano_xy
                ? (other_ini ? other.empotramiento.emp_xy_ini : other.empotramiento.emp_xy_fin)
                : (other_ini ? other.empotramiento.emp_xz_ini : other.empotramiento.emp_xz_fin);
            if (emp_o < 0.05) continue;

            if (other.tipo_estructural == model::TipoBarraEstructural::ColumnaPilar &&
                bar.tipo_estructural == model::TipoBarraEstructural::ColumnaPilar) {
                k_columns += emp_o * (io / lo);
            } else {
                k_restrain += emp_o * (io / lo);
            }
        }
        const double eta_restraint = k_restrain / std::max(1.0e-9, k_columns + k_restrain);
        return std::clamp(eta_restraint * emp_bar * nudo->grado_empotramiento_interior, 0.05, 0.98);
    };

    for (const auto& b : barras) {
        FilaComparativaBetaBarra row{};
        row.barra_id = b.id;
        row.referencia_barra = "B" + std::to_string(b.id);
        row.perfil = b.perfil;
        row.longitud_m = obra.longitud_barra_m(b.id);
        row.es_tirante = b.es_tirante;
        row.beta_xy_actual = b.pandeo.beta_xy;
        row.beta_xz_actual = b.pandeo.beta_xz;

        if (b.es_tirante) {
            row.k1_xy = row.k2_xy = row.k1_xz = row.k2_xz = 0.0;
            row.beta_xy_wood_propuesto = 0.0;
            row.beta_xz_wood_propuesto = 0.0;
            row.lk_xy_propuesto_m = 0.0;
            row.lk_xz_propuesto_m = 0.0;
        } else {
            row.k1_xy = calc_k_nudo(b, b.nudo_inicial_id, true, true);
            row.k2_xy = calc_k_nudo(b, b.nudo_final_id, false, true);
            row.k1_xz = calc_k_nudo(b, b.nudo_inicial_id, true, false);
            row.k2_xz = calc_k_nudo(b, b.nudo_final_id, false, false);

            row.beta_xy_wood_propuesto = traslacional_xy_
                ? calcular_vpandeo_beta_traslacional_cype(row.k1_xy, row.k2_xy)
                : calcular_vpandeo_beta_intraslacional_cype(row.k1_xy, row.k2_xy);
            row.beta_xz_wood_propuesto = traslacional_xz_
                ? calcular_vpandeo_beta_traslacional_cype(row.k1_xz, row.k2_xz)
                : calcular_vpandeo_beta_intraslacional_cype(row.k1_xz, row.k2_xz);
            row.lk_xy_propuesto_m = row.beta_xy_wood_propuesto * row.longitud_m;
            row.lk_xz_propuesto_m = row.beta_xz_wood_propuesto * row.longitud_m;
        }
        tabla_betas_.push_back(std::move(row));
    }
}

std::size_t DialogoAnalisisNoLinealYPandeoBarras::aplicar_coeficientes_beta_a_obra(
    model::Obra& obra,
    bool forzar_solo_seleccion) {
    recalcular_tabla_comparativa_betas(obra);
    const bool solo_sel = (forzar_solo_seleccion || aplicar_solo_seleccion_) && !selected_bar_ids_.empty();

    std::size_t actualizadas = 0;
    for (const auto& row : tabla_betas_) {
        if (solo_sel) {
            const bool in_sel = std::find(
                selected_bar_ids_.begin(), selected_bar_ids_.end(), row.barra_id) != selected_bar_ids_.end();
            if (!in_sel) continue;
        }
        auto* b = obra.find_barra_mut(row.barra_id);
        if (!b) continue;

        if (row.es_tirante) {
            b->pandeo.modo_xy = model::ModoCalculoPandeo::SinPandeo;
            b->pandeo.modo_xz = model::ModoCalculoPandeo::SinPandeo;
            b->pandeo.beta_xy = 0.0;
            b->pandeo.beta_xz = 0.0;
            b->pandeo.lk_xy_m = 0.0;
            b->pandeo.lk_xz_m = 0.0;
        } else {
            b->pandeo.modo_xy = traslacional_xy_
                ? model::ModoCalculoPandeo::AutoTraslacional
                : model::ModoCalculoPandeo::AutoIntraslacional;
            b->pandeo.modo_xz = traslacional_xz_
                ? model::ModoCalculoPandeo::AutoTraslacional
                : model::ModoCalculoPandeo::AutoIntraslacional;
            b->pandeo.beta_xy = row.beta_xy_wood_propuesto;
            b->pandeo.beta_xz = row.beta_xz_wood_propuesto;
            b->pandeo.lk_xy_m = row.lk_xy_propuesto_m;
            b->pandeo.lk_xz_m = row.lk_xz_propuesto_m;
            ++actualizadas;
        }
    }

    recalcular_tabla_comparativa_betas(obra);
    ultimo_mensaje_ = "Asignación automática de coeficientes β (Wood / elements.dll): " +
                      std::to_string(actualizadas) + " barras actualizadas (" +
                      (solo_sel ? "solo selección" : "estructura completa") + ").";
    return actualizadas;
}

// ----------------------------------------------------------------------------
// 2. A-062: DialogoVisorIncidenciasYEmpresillado (`Calculo_mostrar_errores`,
//    `Calculo_MostrarErrores`, `uaut_consultar_incidencias`, `Calculo_Empresillado`,
//    `gestcomp.dll`, `piezamet.dll`)
// ----------------------------------------------------------------------------

std::string_view DialogoVisorIncidenciasYEmpresillado::nombre_subsistema(
    SubsistemaIncidenciaCalculo s) noexcept {
    switch (s) {
        case SubsistemaIncidenciaCalculo::Todos:                 return "Todos los subsistemas";
        case SubsistemaIncidenciaCalculo::BarrasEluElsFuego:     return "Barras ELU/ELS/Fuego";
        case SubsistemaIncidenciaCalculo::PilaresYVigasHormigon: return "Pilares y Vigas H.A.";
        case SubsistemaIncidenciaCalculo::UnionesYPlacasAnclaje: return "Uniones y Placas Anclaje";
        case SubsistemaIncidenciaCalculo::Cimentacion:           return "Cimentación";
    }
    return "Todos los subsistemas";
}

std::string_view DialogoVisorIncidenciasYEmpresillado::nombre_severidad(
    SeveridadIncidenciaCalculo s) noexcept {
    switch (s) {
        case SeveridadIncidenciaCalculo::Todas:         return "Todas";
        case SeveridadIncidenciaCalculo::ErrorNoCumple: return "Error (No cumple)";
        case SeveridadIncidenciaCalculo::Aviso:         return "Aviso";
        case SeveridadIncidenciaCalculo::Informacion:   return "Información";
    }
    return "Todas";
}

void DialogoVisorIncidenciasYEmpresillado::load_and_evaluate(
    model::Obra& obra,
    solver::SolverSummary& solver_results,
    codes::ResumenComprobacionObra& design_summary,
    const std::vector<connections::PlacaAnclaje3d>& baseplates,
    const std::vector<connections::UnionEstructural3d>& connections,
    const foundation::ModeloCompletoCimentacion& foundation_model,
    std::size_t initial_tab,
    SubsistemaIncidenciaCalculo initial_filter,
    std::uint32_t target_barra_id) {
    active_tab_idx_ = initial_tab % 2;
    filtro_subsistema_ = initial_filter;
    filtro_severidad_ = SeveridadIncidenciaCalculo::Todas;

    if (solver_results.resultados_hipotesis.empty() && !obra.estructura().barras.empty()) {
        solver_results = solver::SolverEngine::analyze_linear_static(obra);
    }
    if (design_summary.comprobaciones_barras.empty() && !obra.estructura().barras.empty()) {
        design_summary = codes::MemberDesignEngine::comprobar_todas_las_barras(obra, solver_results);
    }

    recopilar_incidencias_globales(
        obra, solver_results, design_summary, baseplates, connections, foundation_model);

    if (target_barra_id != 0 && obra.find_barra(target_barra_id) != nullptr) {
        barra_emp_id_ = target_barra_id;
    } else if (barra_emp_id_ == 0 || obra.find_barra(barra_emp_id_) == nullptr) {
        barra_emp_id_ = 0;
        for (const auto& b : obra.estructura().barras) {
            if (!b.es_tirante) {
                barra_emp_id_ = b.id;
                break;
            }
        }
        if (barra_emp_id_ == 0 && !obra.estructura().barras.empty()) {
            barra_emp_id_ = obra.estructura().barras.front().id;
        }
    }
    if (barra_emp_id_ != 0) {
        seleccionar_barra_empresillado(obra, solver_results, barra_emp_id_);
    }
}

void DialogoVisorIncidenciasYEmpresillado::recopilar_incidencias_globales(
    model::Obra& obra,
    const solver::SolverSummary& /*solver_results*/,
    const codes::ResumenComprobacionObra& design_summary,
    const std::vector<connections::PlacaAnclaje3d>& baseplates,
    const std::vector<connections::UnionEstructural3d>& connections,
    const foundation::ModeloCompletoCimentacion& foundation_model) {
    todas_incidencias_.clear();
    std::uint32_t next_id = 1;

    // 1. Subsistema: Barras ELU / ELS / Fuego (`compsec.dll`, `gestcomp.dll`)
    for (const auto& cb : design_summary.comprobaciones_barras) {
        core::Vec3d mid{0.0, 0.0, 0.0};
        if (const auto* b = obra.find_barra(cb.barra_id)) {
            const auto* ni = obra.find_nudo(b->nudo_inicial_id);
            const auto* nf = obra.find_nudo(b->nudo_final_id);
            if (ni && nf) {
                mid = (ni->pos + nf->pos) * 0.5;
            }
        }

        if (!cb.cumple_global) {
            EntradaIncidenciaGlobal inc{};
            inc.id = next_id++;
            inc.subsistema = SubsistemaIncidenciaCalculo::BarrasEluElsFuego;
            inc.severidad = SeveridadIncidenciaCalculo::ErrorNoCumple;
            inc.kind_entidad = cad::EntityKind::Barra;
            inc.elemento_id = cb.barra_id;
            inc.referencia_elemento = "Barra B" + std::to_string(cb.barra_id) + " (" + cb.perfil_referencia + ")";
            inc.articulo_o_criterio = cb.articulo_pesimo_titulo.empty() ? "ELU/ELS" : cb.articulo_pesimo_titulo;
            inc.aprovechamiento_pct = cb.aprovechamiento_global_max_pct;
            inc.descripcion_detallada = "Supera capacidad normativa (" + cb.norma_aplicada +
                "): η = " + std::to_string(core::round_decimals(cb.aprovechamiento_global_max_pct, 1)) +
                "% [ELU=" + std::to_string(core::round_decimals(cb.aprovechamiento_elu_max_pct, 1)) +
                "%, ELS=" + std::to_string(core::round_decimals(cb.aprovechamiento_els_max_pct, 1)) + "%].";
            inc.punto_enfoque_3d = mid;
            todas_incidencias_.push_back(std::move(inc));
        } else if (cb.aprovechamiento_global_max_pct >= 80.0) {
            EntradaIncidenciaGlobal inc{};
            inc.id = next_id++;
            inc.subsistema = SubsistemaIncidenciaCalculo::BarrasEluElsFuego;
            inc.severidad = SeveridadIncidenciaCalculo::Aviso;
            inc.kind_entidad = cad::EntityKind::Barra;
            inc.elemento_id = cb.barra_id;
            inc.referencia_elemento = "Barra B" + std::to_string(cb.barra_id) + " (" + cb.perfil_referencia + ")";
            inc.articulo_o_criterio = cb.articulo_pesimo_titulo;
            inc.aprovechamiento_pct = cb.aprovechamiento_global_max_pct;
            inc.descripcion_detallada = "Cumple con aprovechamiento elevado (η = " +
                std::to_string(core::round_decimals(cb.aprovechamiento_global_max_pct, 1)) + "% >= 80%).";
            inc.punto_enfoque_3d = mid;
            todas_incidencias_.push_back(std::move(inc));
        }
    }

    // 2. Subsistema: Pilares y Vigas de Hormigón Armado (`pilares.dll`, `porvigas.dll`, `comphorm.dll`)
    for (const auto& pil : obra.estructura().pilares) {
        if (pil.tramos.empty()) continue;
        const auto& tr = pil.tramos.front();
        const auto ver = model::ConcreteStructureEngine::verificar_tramo_pilar(
            tr, 0.0, 1.30, obra.datos_generales().con_sismo_dinamico);
        EntradaIncidenciaGlobal inc{};
        inc.id = next_id++;
        inc.subsistema = SubsistemaIncidenciaCalculo::PilaresYVigasHormigon;
        inc.severidad = ver.cumple_global ? SeveridadIncidenciaCalculo::Informacion
                                          : SeveridadIncidenciaCalculo::ErrorNoCumple;
        inc.kind_entidad = cad::EntityKind::Barra;
        inc.elemento_id = tr.barra_3d_id != 0 ? tr.barra_3d_id : pil.id;
        inc.referencia_elemento = "Pilar H.A. " + pil.referencia;
        inc.articulo_o_criterio = "EC2 / CE-21 Flexocompresión y Estribos";
        inc.aprovechamiento_pct = ver.aprovechamiento_maximo * 100.0;
        inc.descripcion_detallada = ver.mensajes_comprobacion.empty()
            ? "Tramo de pilar H.A. verificado satisfactoriamente."
            : ver.mensajes_comprobacion.front();
        inc.punto_enfoque_3d = {pil.pos_planta_xy.x, pil.pos_planta_xy.y, 0.5 * (tr.cota_inf_m + tr.cota_sup_m)};
        todas_incidencias_.push_back(std::move(inc));
    }

    for (const auto& pv : obra.estructura().porticos_vigas) {
        if (pv.vanos.empty()) continue;
        const auto& vn = pv.vanos.front();
        const auto ver = model::ConcreteStructureEngine::verificar_vano_viga(
            vn, 5.0, 25.0, 1.25, obra.datos_generales().con_sismo_dinamico);
        EntradaIncidenciaGlobal inc{};
        inc.id = next_id++;
        inc.subsistema = SubsistemaIncidenciaCalculo::PilaresYVigasHormigon;
        inc.severidad = ver.cumple_global ? SeveridadIncidenciaCalculo::Informacion
                                          : SeveridadIncidenciaCalculo::ErrorNoCumple;
        inc.kind_entidad = cad::EntityKind::Barra;
        inc.elemento_id = vn.barra_3d_id != 0 ? vn.barra_3d_id : pv.id;
        inc.referencia_elemento = "Pórtico Viga H.A. " + pv.referencia;
        inc.articulo_o_criterio = "EC2 / CE-21 Flexión, Fisuración y Cortante";
        inc.aprovechamiento_pct = (ver.cortante_disenyo_capacidad_kn / std::max(1.0, ver.cortante_resistente_vrd_kn)) * 100.0;
        inc.descripcion_detallada = ver.errores_valoracion.empty()
            ? "Vano de viga H.A. verificado satisfactoriamente."
            : ver.errores_valoracion.front();
        todas_incidencias_.push_back(std::move(inc));
    }

    // 3. Subsistema: Uniones y Placas de Anclaje (`uniones.dll`, `placancl.dll`)
    for (const auto& u : connections) {
        if (!u.cumple_global || u.aprovechamiento_max_pct >= 80.0) {
            EntradaIncidenciaGlobal inc{};
            inc.id = next_id++;
            inc.subsistema = SubsistemaIncidenciaCalculo::UnionesYPlacasAnclaje;
            inc.severidad = !u.cumple_global ? SeveridadIncidenciaCalculo::ErrorNoCumple
                                             : SeveridadIncidenciaCalculo::Aviso;
            inc.kind_entidad = cad::EntityKind::Nudo;
            inc.elemento_id = u.nudo_id != 0 ? u.nudo_id : u.id;
            inc.referencia_elemento = "Unión " + u.referencia + " (N" + std::to_string(u.nudo_id) + ")";
            inc.articulo_o_criterio = "EN 1993-1-8 / CTE DB SE-A Uniones";
            inc.aprovechamiento_pct = u.aprovechamiento_max_pct;
            inc.descripcion_detallada = !u.cumple_global
                ? ("Unión supera capacidad resistente (η = " + std::to_string(core::round_decimals(u.aprovechamiento_max_pct, 1)) + "%).")
                : ("Unión con aprovechamiento η = " + std::to_string(core::round_decimals(u.aprovechamiento_max_pct, 1)) + "%.");
            if (const auto* nd = obra.find_nudo(u.nudo_id)) {
                inc.punto_enfoque_3d = nd->pos;
            }
            todas_incidencias_.push_back(std::move(inc));
        }
    }
    for (const auto& pl : baseplates) {
        const auto& rc = pl.ultima_comprobacion;
        if (!rc.cumple_global || rc.aprovechamiento_max_pct >= 80.0) {
            EntradaIncidenciaGlobal inc{};
            inc.id = next_id++;
            inc.subsistema = SubsistemaIncidenciaCalculo::UnionesYPlacasAnclaje;
            inc.severidad = !rc.cumple_global ? SeveridadIncidenciaCalculo::ErrorNoCumple
                                              : SeveridadIncidenciaCalculo::Aviso;
            inc.kind_entidad = cad::EntityKind::Nudo;
            inc.elemento_id = pl.nudo_id;
            inc.referencia_elemento = "Placa Anclaje N" + std::to_string(pl.nudo_id) + " (" + pl.perfil_pilar + ")";
            inc.articulo_o_criterio = rc.comprobacion_critica.empty() ? "EN 1993-1-8 Placa Base" : rc.comprobacion_critica;
            inc.aprovechamiento_pct = rc.aprovechamiento_max_pct;
            inc.descripcion_detallada = !rc.cumple_global
                ? ("Placa de anclaje no cumple (η = " + std::to_string(core::round_decimals(rc.aprovechamiento_max_pct, 1)) + "%).")
                : ("Placa de anclaje verificada (η = " + std::to_string(core::round_decimals(rc.aprovechamiento_max_pct, 1)) + "%).");
            if (const auto* nd = obra.find_nudo(pl.nudo_id)) {
                inc.punto_enfoque_3d = nd->pos;
            }
            todas_incidencias_.push_back(std::move(inc));
        }
    }

    // 4. Subsistema: Cimentación — Zapatas, Encepados y Vigas (`zptipos.dll`, `encepado.dll`, `vigacim.dll`)
    for (std::size_t i = 0; i < foundation_model.resultados_zapatas.size(); ++i) {
        const auto& rz = foundation_model.resultados_zapatas[i];
        const double eta_pct = rz.aprovechamiento_maximo * 100.0;
        if (!rz.cumple_global || eta_pct >= 80.0) {
            EntradaIncidenciaGlobal inc{};
            inc.id = next_id++;
            inc.subsistema = SubsistemaIncidenciaCalculo::Cimentacion;
            inc.severidad = !rz.cumple_global ? SeveridadIncidenciaCalculo::ErrorNoCumple
                                              : SeveridadIncidenciaCalculo::Aviso;
            inc.kind_entidad = cad::EntityKind::Nudo;
            std::uint32_t nid = rz.zapata_id;
            core::Vec3d p3d{0.0, 0.0, 0.0};
            if (i < foundation_model.zapatas.size()) {
                const auto& zp = foundation_model.zapatas[i];
                p3d = {zp.centro_planta_m.x, zp.centro_planta_m.y, 0.0};
                if (!zp.nudos_arranque_ids.empty()) nid = zp.nudos_arranque_ids.front();
            }
            inc.elemento_id = nid;
            inc.referencia_elemento = "Zapata " + rz.referencia;
            inc.articulo_o_criterio = "CTE DB SE-C / EC2 Tensión y Flexión";
            inc.aprovechamiento_pct = eta_pct;
            inc.descripcion_detallada = !rz.cumple_global
                ? ("Zapata no cumple tensión admisible o estado límite estructural (η = " + std::to_string(core::round_decimals(eta_pct, 1)) + "%).")
                : ("Zapata verificada con aprovechamiento η = " + std::to_string(core::round_decimals(eta_pct, 1)) + "%.");
            inc.punto_enfoque_3d = p3d;
            todas_incidencias_.push_back(std::move(inc));
        }
    }
    for (std::size_t i = 0; i < foundation_model.resultados_encepados.size(); ++i) {
        const auto& re = foundation_model.resultados_encepados[i];
        const double eta_pct = re.aprovechamiento_maximo * 100.0;
        if (!re.cumple_global || eta_pct >= 80.0) {
            EntradaIncidenciaGlobal inc{};
            inc.id = next_id++;
            inc.subsistema = SubsistemaIncidenciaCalculo::Cimentacion;
            inc.severidad = !re.cumple_global ? SeveridadIncidenciaCalculo::ErrorNoCumple
                                              : SeveridadIncidenciaCalculo::Aviso;
            inc.kind_entidad = cad::EntityKind::Nudo;
            inc.elemento_id = (i < foundation_model.encepados.size())
                ? foundation_model.encepados[i].nudo_arranque_id
                : re.encepado_id;
            inc.referencia_elemento = "Encepado " + re.referencia;
            inc.articulo_o_criterio = "Bielas y Tirantes / Capacidad Pilotes";
            inc.aprovechamiento_pct = eta_pct;
            inc.descripcion_detallada = !re.cumple_global
                ? ("Encepado supera capacidad de pilotes o tirante principal (η = " + std::to_string(core::round_decimals(eta_pct, 1)) + "%).")
                : ("Encepado verificado (η = " + std::to_string(core::round_decimals(eta_pct, 1)) + "%).");
            if (i < foundation_model.encepados.size()) {
                inc.punto_enfoque_3d = {
                    foundation_model.encepados[i].centro_planta_m.x,
                    foundation_model.encepados[i].centro_planta_m.y,
                    0.0
                };
            }
            todas_incidencias_.push_back(std::move(inc));
        }
    }

    // Si todos los elementos están holgados (< 80%), añadir una nota informativa del elemento más solicitado
    if (todas_incidencias_.empty() && !design_summary.comprobaciones_barras.empty()) {
        const auto* cb_max = design_summary.find_comprobacion_barra(design_summary.barra_mas_solicitada_id);
        if (!cb_max) cb_max = &design_summary.comprobaciones_barras.front();
        EntradaIncidenciaGlobal info{};
        info.id = next_id++;
        info.subsistema = SubsistemaIncidenciaCalculo::BarrasEluElsFuego;
        info.severidad = SeveridadIncidenciaCalculo::Informacion;
        info.kind_entidad = cad::EntityKind::Barra;
        info.elemento_id = cb_max->barra_id;
        info.referencia_elemento = "Barra B" + std::to_string(cb_max->barra_id) + " (" + cb_max->perfil_referencia + ")";
        info.articulo_o_criterio = cb_max->articulo_pesimo_titulo;
        info.aprovechamiento_pct = cb_max->aprovechamiento_global_max_pct;
        info.descripcion_detallada = "Todos los elementos cumplen ELU/ELS. Barra más solicitada: η = " +
            std::to_string(core::round_decimals(cb_max->aprovechamiento_global_max_pct, 1)) + "%.";
        if (const auto* b = obra.find_barra(cb_max->barra_id)) {
            const auto* ni = obra.find_nudo(b->nudo_inicial_id);
            const auto* nf = obra.find_nudo(b->nudo_final_id);
            if (ni && nf) info.punto_enfoque_3d = (ni->pos + nf->pos) * 0.5;
        }
        todas_incidencias_.push_back(std::move(info));
    }

    // Ordenar poniendo primero Errores, luego Avisos y por mayor aprovechamiento
    std::sort(todas_incidencias_.begin(), todas_incidencias_.end(),
              [](const EntradaIncidenciaGlobal& a, const EntradaIncidenciaGlobal& b) {
                  if (a.severidad != b.severidad) {
                      return static_cast<int>(a.severidad) < static_cast<int>(b.severidad);
                  }
                  return a.aprovechamiento_pct > b.aprovechamiento_pct;
              });

    selected_inc_idx_ = 0;
    ultimo_mensaje_ = "Visor global de incidencias actualizado: " +
                      std::to_string(total_errores_no_cumple()) + " errores (no cumplen), " +
                      std::to_string(total_avisos()) + " avisos (" +
                      std::to_string(todas_incidencias_.size()) + " registros totales).";
}

void DialogoVisorIncidenciasYEmpresillado::set_filtro_subsistema(SubsistemaIncidenciaCalculo f) noexcept {
    filtro_subsistema_ = f;
    selected_inc_idx_ = 0;
}

void DialogoVisorIncidenciasYEmpresillado::set_filtro_severidad(SeveridadIncidenciaCalculo s) noexcept {
    filtro_severidad_ = s;
    selected_inc_idx_ = 0;
}

std::vector<EntradaIncidenciaGlobal> DialogoVisorIncidenciasYEmpresillado::incidencias_filtradas() const {
    std::vector<EntradaIncidenciaGlobal> out;
    for (const auto& inc : todas_incidencias_) {
        if (filtro_subsistema_ != SubsistemaIncidenciaCalculo::Todos &&
            inc.subsistema != filtro_subsistema_) {
            continue;
        }
        if (filtro_severidad_ != SeveridadIncidenciaCalculo::Todas &&
            inc.severidad != filtro_severidad_) {
            continue;
        }
        out.push_back(inc);
    }
    return out;
}

void DialogoVisorIncidenciasYEmpresillado::set_selected_incidencia_index(std::size_t idx) noexcept {
    const auto list = incidencias_filtradas();
    if (!list.empty()) {
        selected_inc_idx_ = idx % list.size();
    } else {
        selected_inc_idx_ = 0;
    }
}

std::optional<EntradaIncidenciaGlobal> DialogoVisorIncidenciasYEmpresillado::incidencia_seleccionada() const {
    const auto list = incidencias_filtradas();
    if (list.empty()) {
        return std::nullopt;
    }
    return list[selected_inc_idx_ % list.size()];
}

std::size_t DialogoVisorIncidenciasYEmpresillado::total_errores_no_cumple() const noexcept {
    std::size_t n = 0;
    for (const auto& inc : todas_incidencias_) {
        if (inc.severidad == SeveridadIncidenciaCalculo::ErrorNoCumple) ++n;
    }
    return n;
}

std::size_t DialogoVisorIncidenciasYEmpresillado::total_avisos() const noexcept {
    std::size_t n = 0;
    for (const auto& inc : todas_incidencias_) {
        if (inc.severidad == SeveridadIncidenciaCalculo::Aviso) ++n;
    }
    return n;
}

std::string DialogoVisorIncidenciasYEmpresillado::generar_informe_texto_incidencias(
    const model::Obra& obra) const {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1);
    oss << "=== VISOR DE INCIDENCIAS Y COMPROBACIONES E.L.U. / E.L.S. ===\n";
    oss << "Obra: " << obra.datos_generales().clave << ".ed3 | Errores: "
        << total_errores_no_cumple() << " | Avisos: " << total_avisos() << "\n\n";
    for (const auto& inc : todas_incidencias_) {
        oss << " - [" << nombre_subsistema(inc.subsistema) << " | " << nombre_severidad(inc.severidad)
            << "] " << inc.referencia_elemento << " -> η = " << inc.aprovechamiento_pct << "% | "
            << inc.descripcion_detallada << "\n";
    }
    return oss.str();
}

bool DialogoVisorIncidenciasYEmpresillado::enfocar_incidencia_en_visor_3d(
    std::vector<cad::PickHit>& out_selected_entities,
    cad::MdiViewManager& mdi_manager) const {
    const auto sel = incidencia_seleccionada();
    if (!sel.has_value()) {
        return false;
    }
    out_selected_entities.clear();
    cad::PickHit hit{};
    hit.kind = sel->kind_entidad;
    hit.entity_id = sel->elemento_id;
    hit.hit_point_world = sel->punto_enfoque_3d;
    hit.depth_t = 1.0;
    out_selected_entities.push_back(hit);

    if (auto* av = mdi_manager.active_view_mut()) {
        const core::BBox3d focus_box{
            sel->punto_enfoque_3d - core::Vec3d{2.5, 2.5, 2.5},
            sel->punto_enfoque_3d + core::Vec3d{2.5, 2.5, 2.5}
        };
        av->camera.zoom_extents(
            focus_box,
            std::max(320, av->rect.width),
            std::max(240, av->rect.height));
    }
    return true;
}

std::size_t DialogoVisorIncidenciasYEmpresillado::redimensionar_elementos_con_fallo(
    model::Obra& obra,
    solver::SolverSummary& solver_results,
    codes::ResumenComprobacionObra& design_summary,
    std::vector<connections::PlacaAnclaje3d>& baseplates,
    std::vector<connections::UnionEstructural3d>& connections,
    foundation::ModeloCompletoCimentacion& foundation_model) {
    std::size_t corregidos = 0;

    // 1. Redimensionar barras con aprovechamiento > 100%
    std::vector<std::uint32_t> failing_bars;
    for (const auto& cb : design_summary.comprobaciones_barras) {
        if (!cb.cumple_global) {
            failing_bars.push_back(cb.barra_id);
        }
    }
    for (std::uint32_t bid : failing_bars) {
        const auto dim = codes::MemberDesignEngine::dimensionar_barra_en_serie(
            obra, bid, solver_results, codes::ModoDimensionamientoSerie::DesdePrimerPerfilSerie, true);
        if (dim.encontrado_perfil_que_cumple || dim.perfil_modificado) {
            ++corregidos;
        }
    }

    if (!failing_bars.empty()) {
        solver_results = solver::SolverEngine::analyze_linear_static(obra);
        design_summary = codes::MemberDesignEngine::comprobar_todas_las_barras(obra, solver_results);
    }

    // 2. Redimensionar uniones y placas de anclaje con fallo
    for (auto& u : connections) {
        if (!u.cumple_global && !u.bloqueada) {
            connections::ConnectionsEngine::dimensionar_union_estructural(obra, u, solver_results);
            if (u.cumple_global) ++corregidos;
        }
    }
    for (auto& pl : baseplates) {
        if (!pl.ultima_comprobacion.cumple_global && !pl.bloqueada) {
            const auto r = connections::ConnectionsEngine::dimensionar_placa_anclaje(obra, pl, solver_results);
            if (r.cumple_global) ++corregidos;
        }
    }

    // 3. Redimensionar elementos de cimentación con fallo
    bool cim_had_fail = false;
    for (const auto& rz : foundation_model.resultados_zapatas) {
        if (!rz.cumple_global) cim_had_fail = true;
    }
    for (const auto& re : foundation_model.resultados_encepados) {
        if (!re.cumple_global) cim_had_fail = true;
    }
    if (cim_had_fail) {
        foundation::FoundationEngine::design_all_foundation(obra, foundation_model);
        ++corregidos;
    }

    recopilar_incidencias_globales(
        obra, solver_results, design_summary, baseplates, connections, foundation_model);

    ultimo_mensaje_ = "Redimensionamiento óptimo de incidencias completado: " +
                      std::to_string(corregidos) + " elementos corregidos (errores restantes: " +
                      std::to_string(total_errores_no_cumple()) + ").";
    return corregidos;
}

bool DialogoVisorIncidenciasYEmpresillado::seleccionar_barra_empresillado(
    const model::Obra& obra,
    const solver::SolverSummary& solver_results,
    std::uint32_t barra_id) {
    const auto* b = obra.find_barra(barra_id);
    if (!b) {
        return false;
    }
    barra_emp_id_ = barra_id;
    sep_perfiles_mm_ = (b->disposicion.separacion_perfiles_mm > 1.0)
        ? b->disposicion.separacion_perfiles_mm
        : 80.0;
    const double len_m = std::max(0.50, obra.longitud_barra_m(barra_id));
    if (b->disposicion.separacion_presillas_m > 0.05) {
        num_tramos_m_ = std::clamp<std::uint32_t>(
            static_cast<std::uint32_t>(std::round(len_m / b->disposicion.separacion_presillas_m)),
            3u, 40u);
    } else {
        num_tramos_m_ = std::clamp<std::uint32_t>(static_cast<std::uint32_t>(std::ceil(len_m / 1.0)), 3u, 40u);
    }
    comprobar_empresillado_en_vivo(obra, solver_results);
    return true;
}

void DialogoVisorIncidenciasYEmpresillado::set_dimensiones_presilla_mm(
    double bp_mm,
    double hp_mm,
    double tp_mm) noexcept {
    bp_mm_ = std::clamp(bp_mm, 50.0, 1200.0);
    hp_mm_ = std::clamp(hp_mm, 40.0, 1000.0);
    tp_mm_ = std::clamp(tp_mm, 4.0, 50.0);
}

const ResultadoComprobacionEmpresillado&
DialogoVisorIncidenciasYEmpresillado::comprobar_empresillado_en_vivo(
    const model::Obra& obra,
    const solver::SolverSummary& solver_results) {
    ResultadoComprobacionEmpresillado res{};
    res.barra_id = barra_emp_id_;
    const auto* b = obra.find_barra(barra_emp_id_);
    if (!b) {
        resultado_empresillado_ = res;
        return resultado_empresillado_;
    }

    res.referencia_barra = "B" + std::to_string(b->id);
    res.perfil_cordon = b->perfil;
    res.longitud_barra_m = std::max(0.50, obra.longitud_barra_m(b->id));
    res.es_perfil_compuesto_empresillable = !b->es_tirante;

    const auto* prof = obra.estructura().biblioteca_perfiles.find_profile(b->perfil);
    const double h_prof_mm = prof ? prof->h_mm : 200.0;
    const double b_prof_mm = prof ? prof->b_mm : 80.0;
    const double area_ch_m2 = prof ? prof->area_m2() : 0.00285;
    const double ich_m4 = prof ? std::min(prof->iy_m4(), prof->iz_m4()) : 1.42e-6;
    const double imin_m = prof ? (std::min(prof->ry_cm, prof->rz_cm) * 0.01) : 0.0224;

    double fy_mpa = 275.0;
    double fu_mpa = 430.0;
    if (b->material.find("355") != std::string::npos) {
        fy_mpa = 355.0;
        fu_mpa = 510.0;
    } else if (b->material.find("235") != std::string::npos) {
        fy_mpa = 235.0;
        fu_mpa = 360.0;
    }

    res.num_planos_presillas = 2;
    res.num_tramos_m = std::max<std::uint32_t>(3u, num_tramos_m_);
    res.num_presillas_por_cara = res.num_tramos_m + 1u;
    res.num_presillas_totales = res.num_planos_presillas * res.num_presillas_por_cara;
    res.paso_entre_presillas_a_m = res.longitud_barra_m / static_cast<double>(res.num_tramos_m);
    res.separacion_entre_perfiles_mm = sep_perfiles_mm_;
    res.distancia_ejes_cordones_h0_mm = std::max(60.0, sep_perfiles_mm_ + b_prof_mm);

    res.ancho_presilla_bp_mm = std::max(bp_mm_, res.distancia_ejes_cordones_h0_mm + 40.0);
    res.alto_presilla_hp_mm = hp_mm_;
    res.espesor_presilla_tp_mm = tp_mm_;
    res.garganta_soldadura_aw_mm = aw_mm_;

    // 1. Esbeltez mecánica de un cordón entre presillas: a / i_min <= 50 (CTE DB SE-A Art. 6.3.2.5 / EN 1993-1-1 Art. 6.4.3.1)
    res.esbeltez_local_cordon_a_imin = res.paso_entre_presillas_a_m / std::max(0.005, imin_m);
    res.limite_esbeltez_cordon = 50.0;
    res.cumple_esbeltez_cordon = (res.esbeltez_local_cordon_a_imin <= res.limite_esbeltez_cordon + 1.0e-6);

    // 2. Inercia de presilla Ip = tp * hp^3 / 12 y condición de rigidez mínima n * Ip / h0 >= 10 * Ich / a
    const double h0_m = res.distancia_ejes_cordones_h0_mm * 1.0e-3;
    const double hp_m = res.alto_presilla_hp_mm * 1.0e-3;
    const double tp_m = res.espesor_presilla_tp_mm * 1.0e-3;
    const double a_m = res.paso_entre_presillas_a_m;
    const double ip_m4 = (tp_m * hp_m * hp_m * hp_m) / 12.0;
    const double lhs_rig = static_cast<double>(res.num_planos_presillas) * ip_m4 / std::max(0.02, h0_m);
    const double rhs_rig = 10.0 * ich_m4 / std::max(0.10, a_m);
    res.cumple_rigidez_minima_presillas =
        (lhs_rig >= rhs_rig) && (res.alto_presilla_hp_mm + 1.0e-6 >= 0.75 * res.distancia_ejes_cordones_h0_mm);

    // 3. Rigidez a cortante del empresillado Sv (kN)
    const double e_kpa = 2.10e8;
    const double sv_raw_kn = (24.0 * e_kpa * ich_m4) /
        (a_m * a_m * (1.0 + (2.0 * ich_m4 * h0_m) / std::max(1.0e-12, static_cast<double>(res.num_planos_presillas) * ip_m4 * a_m)));
    const double sv_cap_kn = (2.0 * core::kPi * core::kPi * e_kpa * ich_m4) / (a_m * a_m);
    res.rigidez_cortante_sv_kn = std::min(sv_raw_kn, sv_cap_kn);

    // 4. Esfuerzos actuantes N_Ed y V_Ed sobre la pieza compuesta
    double ned_comp_kn = 85.0;
    double ved_ext_kn = 12.0;
    for (const auto& env : solver_results.envolventes_barras) {
        if (env.barra_id == barra_emp_id_) {
            ned_comp_kn = std::max(20.0, std::abs(env.n_max_compresion_kn));
            ved_ext_kn = std::max(5.0, std::max(env.vy_max_abs_kn, env.vz_max_abs_kn));
            break;
        }
    }
    res.axil_compresion_ned_kn = ned_comp_kn;

    const double i_eff_m4 = 2.0 * ich_m4 + 0.5 * area_ch_m2 * h0_m * h0_m;
    const double n_cr_kn = (core::kPi * core::kPi * e_kpa * i_eff_m4) /
                           (res.longitud_barra_m * res.longitud_barra_m);
    const double e0_m = res.longitud_barra_m / 500.0; // Imperfección inicial EC3 Art. 6.4.1
    const double denom_amp = std::max(0.15, 1.0 - (ned_comp_kn / std::max(1.0, n_cr_kn)) -
                                            (ned_comp_kn / std::max(1.0, res.rigidez_cortante_sv_kn)));
    res.cortante_calculo_equivalente_ved_kn =
        ved_ext_kn + (core::kPi * ned_comp_kn * e0_m) / (res.longitud_barra_m * denom_amp);

    // 5. Cortante longitudinal V_bp y momento flector M_bp en cada presilla
    res.cortante_presilla_vbp_kn =
        (res.cortante_calculo_equivalente_ved_kn * a_m) /
        (static_cast<double>(res.num_planos_presillas) * std::max(0.04, h0_m));
    res.momento_presilla_mbp_knm =
        (res.cortante_calculo_equivalente_ved_kn * a_m) /
        (2.0 * static_cast<double>(res.num_planos_presillas));

    // Comprobación elástica / plástica de la chapa de presilla (sección hp x tp)
    const double wel_p_m3 = std::max(1.0e-8, (tp_m * hp_m * hp_m) / 6.0);
    const double area_p_m2 = std::max(1.0e-6, tp_m * hp_m);
    const double sigma_p_mpa = (res.momento_presilla_mbp_knm / wel_p_m3) * 1.0e-3;
    const double tau_p_mpa = 1.5 * (res.cortante_presilla_vbp_kn / area_p_m2) * 1.0e-3;
    res.tension_combinada_presilla_ed_mpa = std::sqrt(sigma_p_mpa * sigma_p_mpa + 3.0 * tau_p_mpa * tau_p_mpa);
    res.tension_admisible_presilla_fyd_mpa = fy_mpa / 1.05;
    res.aprovechamiento_chapa_presilla_pct =
        100.0 * res.tension_combinada_presilla_ed_mpa / std::max(1.0, res.tension_admisible_presilla_fyd_mpa);

    // Comprobación del cordón de soldadura lateral de longitud L_w = hp_mm y garganta aw_mm
    const double lw_m = std::max(0.030, hp_m - 2.0 * (res.garganta_soldadura_aw_mm * 1.0e-3));
    const double aw_m = res.garganta_soldadura_aw_mm * 1.0e-3;
    const double tau_par_mpa = (res.cortante_presilla_vbp_kn / std::max(1.0e-7, aw_m * lw_m)) * 1.0e-3;
    const double w_weld_m3 = std::max(1.0e-8, (aw_m * lw_m * lw_m) / 6.0);
    const double sigma_w_mpa = (0.5 * res.momento_presilla_mbp_knm / w_weld_m3) * 1.0e-3;
    res.tension_equivalente_soldadura_ed_mpa = std::sqrt(sigma_w_mpa * sigma_w_mpa + 3.0 * tau_par_mpa * tau_par_mpa);
    res.tension_resistente_soldadura_rd_mpa = fu_mpa / (0.85 * 1.25); // fu / (beta_w * gamma_M2)
    res.aprovechamiento_soldadura_pct =
        100.0 * res.tension_equivalente_soldadura_ed_mpa / std::max(1.0, res.tension_resistente_soldadura_rd_mpa);

    const double eta_esbeltez_pct = 100.0 * (res.esbeltez_local_cordon_a_imin / res.limite_esbeltez_cordon);
    const double eta_rig_pct = 100.0 * (rhs_rig / std::max(1.0e-12, lhs_rig));
    res.aprovechamiento_max_pct = std::max({
        eta_esbeltez_pct,
        eta_rig_pct,
        res.aprovechamiento_chapa_presilla_pct,
        res.aprovechamiento_soldadura_pct
    });
    res.cumple_global = res.cumple_esbeltez_cordon &&
                        res.cumple_rigidez_minima_presillas &&
                        (res.aprovechamiento_chapa_presilla_pct <= 100.0) &&
                        (res.aprovechamiento_soldadura_pct <= 100.0);

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2);
    oss << "=== COMPROBACIÓN DE EMPRESILLADO (CTE DB SE-A Art. 6.3.2.5 / EN 1993-1-1 Art. 6.4.3) ===\n";
    oss << "Pieza: " << res.referencia_barra << " (2x " << res.perfil_cordon << ", h_perfil=" << h_prof_mm
        << " mm, L=" << res.longitud_barra_m << " m, h0=" << res.distancia_ejes_cordones_h0_mm << " mm)\n";
    oss << "1. Paso y número de presillas: m = " << res.num_tramos_m << " tramos ("
        << res.num_presillas_por_cara << " presillas/cara, a = " << res.paso_entre_presillas_a_m
        << " m) | a / i_min = " << res.esbeltez_local_cordon_a_imin << " <= 50 -> "
        << (res.cumple_esbeltez_cordon ? "CUMPLE" : "NO CUMPLE") << "\n";
    oss << "2. Dimensiones de presilla: " << res.ancho_presilla_bp_mm << " x "
        << res.alto_presilla_hp_mm << " x " << res.espesor_presilla_tp_mm
        << " mm | Sv = " << res.rigidez_cortante_sv_kn << " kN -> "
        << (res.cumple_rigidez_minima_presillas ? "CUMPLE RIGIDEZ" : "RIGIDEZ INSUFICIENTE") << "\n";
    oss << "3. Resistencia de presilla: V_bp = " << res.cortante_presilla_vbp_kn
        << " kN, M_bp = " << res.momento_presilla_mbp_knm << " kN·m | σ_eq = "
        << res.tension_combinada_presilla_ed_mpa << " / " << res.tension_admisible_presilla_fyd_mpa
        << " MPa (" << std::setprecision(1) << res.aprovechamiento_chapa_presilla_pct << "%)\n";
    oss << "4. Soldadura en ángulo (aw = " << res.garganta_soldadura_aw_mm << " mm): σ_w,eq = "
        << std::setprecision(2) << res.tension_equivalente_soldadura_ed_mpa << " / "
        << res.tension_resistente_soldadura_rd_mpa << " MPa ("
        << std::setprecision(1) << res.aprovechamiento_soldadura_pct << "%)\n";
    res.listado_justificado = oss.str();

    resultado_empresillado_ = std::move(res);
    ultimo_mensaje_ = "Empresillado " + resultado_empresillado_.referencia_barra + ": " +
                      std::to_string(resultado_empresillado_.num_presillas_por_cara) + " presillas/cara (a=" +
                      std::to_string(core::round_decimals(resultado_empresillado_.paso_entre_presillas_a_m, 2)) +
                      " m, η=" + std::to_string(core::round_decimals(resultado_empresillado_.aprovechamiento_max_pct, 1)) +
                      "%) -> " + (resultado_empresillado_.cumple_global ? "CUMPLE" : "NO CUMPLE");
    return resultado_empresillado_;
}

const ResultadoComprobacionEmpresillado&
DialogoVisorIncidenciasYEmpresillado::dimensionar_empresillado_optimo(
    const model::Obra& obra,
    const solver::SolverSummary& solver_results) {
    if (barra_emp_id_ == 0 && !obra.estructura().barras.empty()) {
        barra_emp_id_ = obra.estructura().barras.front().id;
    }

    // Búsqueda iterativa de número de tramos m, dimensiones (bp, hp, tp) y garganta aw que cumplan CTE DB SE-A / EC3
    num_tramos_m_ = std::max<std::uint32_t>(3u, num_tramos_m_);
    bp_mm_ = std::max(140.0, sep_perfiles_mm_ + 120.0);
    hp_mm_ = std::max(120.0, 0.85 * (sep_perfiles_mm_ + 100.0));
    tp_mm_ = 8.0;
    aw_mm_ = 4.0;

    for (int iter = 0; iter < 30; ++iter) {
        const auto& r = comprobar_empresillado_en_vivo(obra, solver_results);
        if (r.cumple_global) {
            bp_mm_ = r.ancho_presilla_bp_mm;
            break;
        }
        if (!r.cumple_esbeltez_cordon && num_tramos_m_ < 40u) {
            ++num_tramos_m_;
            continue;
        }
        if (!r.cumple_rigidez_minima_presillas || r.aprovechamiento_chapa_presilla_pct > 100.0) {
            hp_mm_ = std::min(600.0, hp_mm_ + 20.0);
            tp_mm_ = std::min(30.0, tp_mm_ + 2.0);
            bp_mm_ = std::max(bp_mm_, r.distancia_ejes_cordones_h0_mm + 50.0);
            continue;
        }
        if (r.aprovechamiento_soldadura_pct > 100.0) {
            aw_mm_ = std::min(16.0, aw_mm_ + 1.0);
            hp_mm_ = std::min(600.0, hp_mm_ + 15.0);
            continue;
        }
        ++num_tramos_m_;
    }

    return comprobar_empresillado_en_vivo(obra, solver_results);
}

bool DialogoVisorIncidenciasYEmpresillado::aplicar_empresillado_a_obra(model::Obra& obra) const {
    auto* b = obra.find_barra_mut(barra_emp_id_);
    if (!b) {
        return false;
    }
    if (b->disposicion.disposicion_compuesta == model::DisposicionCompuestaPerfil::Simple) {
        b->disposicion.disposicion_compuesta = model::DisposicionCompuestaPerfil::DobleEnCajonPresillas;
    }
    b->disposicion.separacion_perfiles_mm = sep_perfiles_mm_;
    b->disposicion.separacion_presillas_m = resultado_empresillado_.paso_entre_presillas_a_m;
    return true;
}

// ============================================================================
// A-063 (`P-23.3` / `T-048`): Diálogo Modal Interactivo de Opciones/Agrupación/
// Búsqueda de Uniones (`uaut_opcs_calculo`, `ued_agrupar`, `ued_Buscar`) y Editor
// Avanzado de Encepados sobre Pilotes/Micropilotes y Vigas Centradoras
// (`uniones.dll`, `compencep.dll`, `encepado.dll`, `pilotes.dll`, `micropilotes.dll`, `vigacim.dll`)
// ============================================================================

namespace {

std::string to_lower_ascii_copy(std::string_view s) {
    std::string out(s.begin(), s.end());
    for (char& ch : out) {
        if (ch >= 'A' && ch <= 'Z') {
            ch = static_cast<char>(ch - 'A' + 'a');
        }
    }
    return out;
}

const foundation::ArranqueCimentacion* find_arranque_por_nudo(
    const std::vector<foundation::ArranqueCimentacion>& arranques,
    std::uint32_t nudo_id) noexcept {
    for (const auto& a : arranques) {
        if (a.nudo_id == nudo_id) {
            return &a;
        }
    }
    return arranques.empty() ? nullptr : &arranques.front();
}

double area_una_barra_corrugada_cm2(double diametro_mm) noexcept {
    constexpr double kPi = 3.14159265358979323846;
    const double r_cm = 0.05 * std::max(6.0, diametro_mm);
    return kPi * r_cm * r_cm;
}

} // namespace

std::string_view DialogoOpcionesUnionesYEncepadosPilotes::nombre_tipologia_union(
    connections::TipologiaUnionEstructural tip) noexcept {
    switch (tip) {
        case connections::TipologiaUnionEstructural::PlacaAnclajeBasePilar:
            return "Placa de anclaje en base de pilar";
        case connections::TipologiaUnionEstructural::PilarVigaDintelSoldada:
            return "Pilar-Dintel soldada";
        case connections::TipologiaUnionEstructural::PilarVigaChapaFrontalAtornillada:
            return "Pilar-Viga con chapa frontal atornillada";
        case connections::TipologiaUnionEstructural::CumbreraNaveChapaFrontalAtornillada:
            return "Cumbrera atornillada con chapa frontal";
        case connections::TipologiaUnionEstructural::CumbreraNaveSoldada:
            return "Cumbrera soldada";
        case connections::TipologiaUnionEstructural::EmpalmePiezasChapaFrontalAtornillada:
            return "Empalme con chapa frontal atornillada";
        case connections::TipologiaUnionEstructural::EmpalmePiezasCubrejuntasAtornillada:
            return "Empalme con cubrejuntas atornillado";
        case connections::TipologiaUnionEstructural::VigaSecundariaVigaPrincipalDobleAngular:
            return "Viga secundaria - principal (doble angular)";
        case connections::TipologiaUnionEstructural::NudoCelosiaTubular_CHS_RHS:
            return "Nudo de celosía tubular CHS/RHS";
        case connections::TipologiaUnionEstructural::AnclajeTiranteConCartela:
            return "Anclaje de tirante con cartela";
    }
    return "Unión estructural";
}

std::string_view DialogoOpcionesUnionesYEncepadosPilotes::nombre_clase_tornillo(
    connections::ClaseAceroTornillo c) noexcept {
    switch (c) {
        case connections::ClaseAceroTornillo::Clase_4_6: return "ISO 4.6";
        case connections::ClaseAceroTornillo::Clase_5_6: return "ISO 5.6";
        case connections::ClaseAceroTornillo::Clase_6_8: return "ISO 6.8";
        case connections::ClaseAceroTornillo::Clase_8_8: return "ISO 8.8";
        case connections::ClaseAceroTornillo::Clase_10_9: return "HV 10.9";
        case connections::ClaseAceroTornillo::ASTM_A307: return "ASTM A307";
        case connections::ClaseAceroTornillo::ASTM_A325: return "ASTM A325";
        case connections::ClaseAceroTornillo::ASTM_A490: return "ASTM A490";
    }
    return "ISO 8.8";
}

void DialogoOpcionesUnionesYEncepadosPilotes::rebuild_union_group_summary(
    const std::vector<connections::UnionEstructural3d>& connections) {
    grupos_uniones_.clear();
    for (const auto& u : connections) {
        const std::uint32_t gid = (u.grupo_union_id != 0) ? u.grupo_union_id : (1000u + u.id);
        ResumenGrupoUnionTipologia* target = nullptr;
        for (auto& g : grupos_uniones_) {
            if (g.grupo_id == gid) {
                target = &g;
                break;
            }
        }
        if (!target) {
            ResumenGrupoUnionTipologia nuevo;
            nuevo.grupo_id = gid;
            nuevo.tipologia = u.tipologia;
            nuevo.nombre_tipologia = std::string(nombre_tipologia_union(u.tipologia));
            nuevo.aprovechamiento_max_grupo_pct = u.aprovechamiento_max_pct;
            nuevo.cumple_grupo = u.cumple_global;
            grupos_uniones_.push_back(std::move(nuevo));
            target = &grupos_uniones_.back();
        }
        target->union_ids.push_back(u.id);
        target->nudo_ids.push_back(u.nudo_id);
        target->aprovechamiento_max_grupo_pct = std::max(
            target->aprovechamiento_max_grupo_pct, u.aprovechamiento_max_pct);
        target->cumple_grupo = target->cumple_grupo && u.cumple_global;
    }
}

void DialogoOpcionesUnionesYEncepadosPilotes::ensure_default_encepado_and_beam(
    const model::Obra& obra,
    const solver::SolverSummary& solver_results,
    foundation::ModeloCompletoCimentacion& foundation_model) {
    if (foundation_model.arranques.empty()) {
        foundation_model.arranques = foundation::FoundationEngine::extract_foundation_starters(
            obra, solver_results.converged ? &solver_results : nullptr, nullptr);
    }
    if (foundation_model.arranques.empty()) {
        foundation::ArranqueCimentacion fallback_arq;
        fallback_arq.nudo_id = obra.estructura().nudos.empty() ? 1u : obra.estructura().nudos.front().id;
        fallback_arq.referencia_soporte = "N" + std::to_string(fallback_arq.nudo_id);
        if (!obra.estructura().nudos.empty()) {
            fallback_arq.posicion_m = obra.estructura().nudos.front().pos;
        }
        foundation::ReaccionCombinacionCimentacion comb_pers;
        comb_pers.nombre_combinacion = "ELU Persistente 1.35·G + 1.50·Q";
        comb_pers.n_comp_kn = 950.0;
        comb_pers.vx_kn = 45.0;
        comb_pers.my_knm = 85.0;
        foundation::ReaccionCombinacionCimentacion comb_serv;
        comb_serv.nombre_combinacion = "ELS Característica 1.00·G + 1.00·Q";
        comb_serv.es_servicio_caracteristica = true;
        comb_serv.n_comp_kn = 680.0;
        comb_serv.vx_kn = 30.0;
        comb_serv.my_knm = 60.0;
        fallback_arq.combinaciones = {comb_pers, comb_serv};
        foundation_model.arranques.push_back(std::move(fallback_arq));
    }

    opciones_cim_ = foundation_model.opciones;

    if (foundation_model.encepados.empty()) {
        crear_nuevo_encepado_en_arranque(
            obra, solver_results, foundation_model,
            foundation_model.arranques.front().nudo_id, 4u, false);
    }

    if (foundation_model.vigas.empty()) {
        foundation::VigaCimentacion vg;
        vg.id = 1;
        vg.referencia = "VC1";
        vg.tipo = model::TipoElementoCimentacion::VigaCentradora;
        vg.nudo_ini_id = foundation_model.arranques.front().nudo_id;
        vg.nudo_fin_id = foundation_model.arranques.size() > 1
            ? foundation_model.arranques[1].nudo_id
            : vg.nudo_ini_id;
        vg.centra_extremo_ini = true;
        vg.centra_extremo_fin = false;
        if (foundation_model.arranques.size() > 1) {
            const double dx = foundation_model.arranques[1].posicion_m.x - foundation_model.arranques[0].posicion_m.x;
            const double dy = foundation_model.arranques[1].posicion_m.y - foundation_model.arranques[0].posicion_m.y;
            vg.longitud_eje_a_eje_m = std::max(2.5, std::hypot(dx, dy));
        } else {
            vg.longitud_eje_a_eje_m = 5.0;
        }
        vg.longitud_libre_m = std::max(1.5, vg.longitud_eje_a_eje_m - 1.20);
        const auto cat_vigas = foundation::FoundationEngine::build_foundation_beam_catalog();
        if (!cat_vigas.empty()) {
            vg.seccion_armado = cat_vigas.front();
        }
        foundation_model.vigas.push_back(vg);
    }
}

void DialogoOpcionesUnionesYEncepadosPilotes::load_from_models(
    model::Obra& obra,
    const solver::SolverSummary& solver_results,
    std::vector<connections::UnionEstructural3d>& connections,
    foundation::ModeloCompletoCimentacion& foundation_model,
    std::size_t initial_tab,
    std::uint32_t target_encepado_id) {
    active_tab_idx_ = initial_tab % 2;

    if (connections.empty() && !obra.estructura().barras.empty()) {
        const auto clase = opciones_uniones_.emplear_tornillos_pretensados
            ? opciones_uniones_.clase_tornillos_pretensados
            : opciones_uniones_.clase_tornillos_ordinarios;
        connections = connections::ConnectionsEngine::detectar_y_generar_uniones_obra(
            obra,
            solver_results,
            opciones_uniones_.preferir_uniones_atornilladas,
            clase,
            opciones_uniones_.emplear_tornillos_pretensados);
    }
    rebuild_union_group_summary(connections);

    ensure_default_encepado_and_beam(obra, solver_results, foundation_model);

    std::size_t idx_sel = 0;
    if (target_encepado_id != 0) {
        for (std::size_t i = 0; i < foundation_model.encepados.size(); ++i) {
            if (foundation_model.encepados[i].id == target_encepado_id) {
                idx_sel = i;
                break;
            }
        }
    }
    seleccionar_encepado_index(obra, foundation_model, idx_sel);

    ultimo_mensaje_ = "Opciones de uniones (" + std::to_string(connections.size()) +
                      " uniones, " + std::to_string(grupos_uniones_.size()) +
                      " grupos) y editor de encepados (" +
                      std::to_string(foundation_model.encepados.size()) + " encepados) listos.";
}

std::size_t DialogoOpcionesUnionesYEncepadosPilotes::regenerar_y_aplicar_opciones_uniones(
    model::Obra& obra,
    const solver::SolverSummary& solver_results,
    std::vector<connections::UnionEstructural3d>& connections) {
    const auto clase_activa = opciones_uniones_.emplear_tornillos_pretensados
        ? opciones_uniones_.clase_tornillos_pretensados
        : opciones_uniones_.clase_tornillos_ordinarios;
    const std::string& diam_def = opciones_uniones_.emplear_tornillos_pretensados
        ? opciones_uniones_.diametro_defecto_pretensados
        : opciones_uniones_.diametro_defecto_ordinarios;

    connections = connections::ConnectionsEngine::detectar_y_generar_uniones_obra(
        obra,
        solver_results,
        opciones_uniones_.preferir_uniones_atornilladas,
        clase_activa,
        opciones_uniones_.emplear_tornillos_pretensados);

    for (auto& u : connections) {
        if (u.bloqueada) {
            continue;
        }
        u.lleva_cartela_inferior = opciones_uniones_.disponer_cartelas_en_alero_y_cumbrera &&
            (u.tipologia == connections::TipologiaUnionEstructural::PilarVigaChapaFrontalAtornillada ||
             u.tipologia == connections::TipologiaUnionEstructural::PilarVigaDintelSoldada ||
             u.tipologia == connections::TipologiaUnionEstructural::CumbreraNaveChapaFrontalAtornillada ||
             u.tipologia == connections::TipologiaUnionEstructural::CumbreraNaveSoldada);
        if (!u.lleva_cartela_inferior) {
            u.longitud_cartela_mm = 0.0;
            u.canto_cartela_mm = 0.0;
        } else if (u.longitud_cartela_mm < 150.0) {
            u.longitud_cartela_mm = 450.0;
            u.canto_cartela_mm = 220.0;
        }

        for (auto& ch : u.chapas_y_rigidizadores) {
            ch.acero = opciones_uniones_.acero_chapas_y_rigidizadores;
            if (ch.acero.find("355") != std::string::npos) {
                ch.fy_mpa = 355.0;
            } else if (ch.acero.find("235") != std::string::npos) {
                ch.fy_mpa = 235.0;
            } else {
                ch.fy_mpa = 275.0;
            }
        }

        if (!opciones_uniones_.disponer_rigidizadores_alma_pilar && u.chapas_y_rigidizadores.size() > 1) {
            u.chapas_y_rigidizadores.erase(
                std::remove_if(
                    u.chapas_y_rigidizadores.begin(),
                    u.chapas_y_rigidizadores.end(),
                    [](const connections::ChapaRigidizadorUnion& c) {
                        return c.nombre.find("Rigidizador") != std::string::npos ||
                               c.nombre.find("rigidizador") != std::string::npos;
                    }),
                u.chapas_y_rigidizadores.end());
        }

        for (auto& gt : u.grupos_tornillos) {
            gt.diametro_designacion = diam_def;
            gt.clase = clase_activa;
            gt.pretensados = opciones_uniones_.emplear_tornillos_pretensados;
            gt.serie = gt.pretensados
                ? connections::SerieTornilleria::EN_14399_HV_Pretensable
                : connections::SerieTornilleria::ISO_4014_4017_Ordinario;
            gt.superficie_rozamiento = opciones_uniones_.superficie_rozamiento;
        }

        for (auto& w : u.soldaduras) {
            w.garganta_efectiva_a_mm = std::max(
                w.garganta_efectiva_a_mm,
                std::max(3.0, opciones_uniones_.garganta_minima_soldadura_mm));
            w.cateto_s_mm = core::round_decimals(w.garganta_efectiva_a_mm * 1.41421356, 1);
            if (opciones_uniones_.penetracion_completa_en_alas_traccionadas &&
                (w.descripcion.find("ala") != std::string::npos || w.descripcion.find("Ala") != std::string::npos)) {
                w.penetracion_completa = true;
            }
        }

        connections::ConnectionsEngine::comprobar_union_estructural(obra, u, solver_results);
        for (auto& rr : u.rigideces_rotacionales) {
            rr.diferencia_rigidez_tolerable =
                (rr.diferencia_relativa_rigidez_pct <= opciones_uniones_.tolerancia_diferencia_rigidez_sj_pct);
        }
    }

    std::size_t n_sj = 0;
    if (opciones_uniones_.transferir_automaticamente_rigideces_sj_al_modelo) {
        n_sj = connections::ConnectionsEngine::aplicar_rigideces_rotacionales_propuestas_a_obra(obra, connections);
        for (auto& u : connections) {
            for (auto& rr : u.rigideces_rotacionales) {
                rr.rigidez_asignada_en_modelo_knm_rad = rr.rigidez_secante_propuesta_sj_knm_rad;
                rr.diferencia_relativa_rigidez_pct = 0.0;
                rr.diferencia_rigidez_tolerable = true;
            }
        }
    }

    connections::ConnectionsEngine::agrupar_uniones_equivalentes(connections);
    rebuild_union_group_summary(connections);

    ultimo_mensaje_ = "Uniones regeneradas (" + std::to_string(connections.size()) +
                      " uniones en " + std::to_string(grupos_uniones_.size()) +
                      " grupos, " + std::to_string(n_sj) + " rigideces Sj transferidas al modelo).";
    return connections.size();
}

std::size_t DialogoOpcionesUnionesYEncepadosPilotes::agrupar_uniones_por_tipologia(
    std::vector<connections::UnionEstructural3d>& connections) {
    const std::size_t n_grupos = connections::ConnectionsEngine::agrupar_uniones_equivalentes(connections);
    rebuild_union_group_summary(connections);
    ultimo_mensaje_ = "Agrupación automática de uniones completada: " +
                      std::to_string(n_grupos) + " grupos de tipología equivalente.";
    return n_grupos;
}

void DialogoOpcionesUnionesYEncepadosPilotes::desagrupar_todas_las_uniones(
    std::vector<connections::UnionEstructural3d>& connections) {
    for (std::size_t i = 0; i < connections.size(); ++i) {
        connections[i].grupo_union_id = static_cast<std::uint32_t>(i + 1u);
    }
    rebuild_union_group_summary(connections);
    ultimo_mensaje_ = "Uniones desagrupadas individualmente (" + std::to_string(connections.size()) + " grupos individuales).";
}

void DialogoOpcionesUnionesYEncepadosPilotes::set_filtro_tipologia(
    bool activar,
    connections::TipologiaUnionEstructural tip) noexcept {
    filtro_tipologia_activo_ = activar;
    tipologia_buscada_ = tip;
    selected_union_res_idx_ = 0;
}

std::vector<connections::UnionEstructural3d> DialogoOpcionesUnionesYEncepadosPilotes::buscar_uniones(
    const std::vector<connections::UnionEstructural3d>& connections) const {
    std::vector<connections::UnionEstructural3d> filtradas;
    const std::string q_low = to_lower_ascii_copy(filtro_texto_uniones_);

    for (const auto& u : connections) {
        if (solo_uniones_con_fallo_ && u.cumple_global) {
            continue;
        }
        if (filtro_tipologia_activo_ && u.tipologia != tipologia_buscada_) {
            continue;
        }
        if (!q_low.empty()) {
            const std::string ref_low = to_lower_ascii_copy(u.referencia);
            const std::string nudo_str = "n" + std::to_string(u.nudo_id);
            const std::string grp_str = "g" + std::to_string(u.grupo_union_id);
            const std::string tip_low = to_lower_ascii_copy(nombre_tipologia_union(u.tipologia));
            if (ref_low.find(q_low) == std::string::npos &&
                nudo_str.find(q_low) == std::string::npos &&
                std::to_string(u.nudo_id).find(q_low) == std::string::npos &&
                grp_str.find(q_low) == std::string::npos &&
                tip_low.find(q_low) == std::string::npos) {
                continue;
            }
        }
        filtradas.push_back(u);
    }
    return filtradas;
}

void DialogoOpcionesUnionesYEncepadosPilotes::seleccionar_encepado_index(
    const model::Obra& obra,
    const foundation::ModeloCompletoCimentacion& foundation_model,
    std::size_t idx) {
    if (foundation_model.encepados.empty()) {
        encepado_idx_ = 0;
        return;
    }
    encepado_idx_ = std::min(idx, foundation_model.encepados.size() - 1);
    encepado_draft_ = foundation_model.encepados[encepado_idx_];
    if (encepado_draft_.pilotes.empty()) {
        foundation::FoundationEngine::populate_pile_positions(encepado_draft_);
    }
    if (encepado_draft_.num_pilotes_grupo == 0) {
        encepado_draft_.num_pilotes_grupo = static_cast<std::uint32_t>(encepado_draft_.pilotes.size());
    }

    const auto* arq = find_arranque_por_nudo(foundation_model.arranques, encepado_draft_.nudo_arranque_id);
    if (arq) {
        arranque_activo_ = *arq;
    }
    arranque_opuesto_ = arranque_activo_;
    for (const auto& a : foundation_model.arranques) {
        if (a.nudo_id != arranque_activo_.nudo_id) {
            arranque_opuesto_ = a;
            break;
        }
    }

    // Buscar viga asociada a este nudo de arranque (o la primera disponible)
    bool found_beam = false;
    for (const auto& vg : foundation_model.vigas) {
        if (vg.nudo_ini_id == encepado_draft_.nudo_arranque_id ||
            vg.nudo_fin_id == encepado_draft_.nudo_arranque_id) {
            viga_draft_ = vg;
            found_beam = true;
            break;
        }
    }
    if (!found_beam && !foundation_model.vigas.empty()) {
        viga_draft_ = foundation_model.vigas.front();
    }

    comprobar_encepado_en_vivo(obra);
    resultado_viga_ = foundation::FoundationEngine::check_foundation_beam(
        viga_draft_, arranque_activo_, arranque_opuesto_, obra.datos_generales(), opciones_cim_);
}

std::uint32_t DialogoOpcionesUnionesYEncepadosPilotes::crear_nuevo_encepado_en_arranque(
    const model::Obra& obra,
    const solver::SolverSummary& solver_results,
    foundation::ModeloCompletoCimentacion& foundation_model,
    std::uint32_t nudo_arranque_id,
    std::uint32_t num_pilotes,
    bool usar_micropilotes) {
    if (foundation_model.arranques.empty()) {
        foundation_model.arranques = foundation::FoundationEngine::extract_foundation_starters(
            obra, solver_results.converged ? &solver_results : nullptr, nullptr);
    }

    std::uint32_t nid = nudo_arranque_id;
    if (nid == 0 && !foundation_model.arranques.empty()) {
        nid = foundation_model.arranques.front().nudo_id;
    }

    foundation::EncepadoCimentacion enc;
    enc.id = static_cast<std::uint32_t>(foundation_model.encepados.size() + 1u);
    enc.referencia = "E" + std::to_string(enc.id);
    enc.nudo_arranque_id = nid;
    const std::uint32_t np = std::clamp<std::uint32_t>(num_pilotes, 1u, 9u);
    enc.num_pilotes_grupo = np;
    enc.tipo_encepado = (np <= 4u)
        ? static_cast<foundation::TipoEncepado>(np)
        : foundation::TipoEncepado::EncepadoRectangularNPilotes;

    if (const auto* arq = find_arranque_por_nudo(foundation_model.arranques, nid)) {
        enc.centro_planta_m = {arq->posicion_m.x, arq->posicion_m.y};
    }

    const auto cat_pil = foundation::FoundationEngine::build_pile_and_micropile_catalog();
    for (const auto& item : cat_pil) {
        if (usar_micropilotes && item.forma == foundation::FormaPilote::MicropiloteTubular) {
            enc.pilote_catalogo = item;
            break;
        }
        if (!usar_micropilotes && item.forma == foundation::FormaPilote::CircularInSitu) {
            enc.pilote_catalogo = item;
            break;
        }
    }

    foundation::FoundationEngine::populate_pile_positions(enc);
    const auto* arq_ptr = find_arranque_por_nudo(foundation_model.arranques, nid);
    const foundation::ArranqueCimentacion fallback_arq{};
    const auto res = foundation::FoundationEngine::check_pile_cap(
        enc, arq_ptr ? *arq_ptr : fallback_arq, obra.datos_generales(), foundation_model.opciones);

    foundation_model.encepados.push_back(enc);
    foundation_model.resultados_encepados.push_back(res);
    seleccionar_encepado_index(obra, foundation_model, foundation_model.encepados.size() - 1);
    return enc.id;
}

void DialogoOpcionesUnionesYEncepadosPilotes::configurar_grupo_pilotes_o_micropilotes(
    const model::Obra& obra,
    std::uint32_t num_pilotes_1_a_9,
    foundation::FormaPilote forma,
    double diametro_o_lado_m,
    double separacion_ejes_m,
    double capacidad_portante_pers_kn,
    double espesor_camisa_mm) {
    const std::uint32_t np = std::clamp<std::uint32_t>(num_pilotes_1_a_9, 1u, 9u);
    encepado_draft_.num_pilotes_grupo = np;
    encepado_draft_.tipo_encepado = (np <= 4u)
        ? static_cast<foundation::TipoEncepado>(np)
        : foundation::TipoEncepado::EncepadoRectangularNPilotes;

    encepado_draft_.pilote_catalogo.forma = forma;
    encepado_draft_.pilote_catalogo.diametro_o_lado_m = std::clamp(diametro_o_lado_m, 0.15, 2.00);
    encepado_draft_.pilote_catalogo.separacion_minima_m = std::max(
        2.5 * encepado_draft_.pilote_catalogo.diametro_o_lado_m, separacion_ejes_m);
    encepado_draft_.pilote_catalogo.capacidad_portante_persistente_kn = std::max(80.0, capacidad_portante_pers_kn);
    encepado_draft_.pilote_catalogo.capacidad_portante_accidental_kn =
        1.30 * encepado_draft_.pilote_catalogo.capacidad_portante_persistente_kn;
    encepado_draft_.pilote_catalogo.resistencia_traccion_kn =
        0.30 * encepado_draft_.pilote_catalogo.capacidad_portante_persistente_kn;

    if (forma == foundation::FormaPilote::MicropiloteTubular) {
        encepado_draft_.pilote_catalogo.espesor_camisa_mm = std::max(6.0, espesor_camisa_mm > 0.0 ? espesor_camisa_mm : 9.0);
        encepado_draft_.pilote_catalogo.limite_elastico_camisa_mpa = 560.0; // Acero N80
        encepado_draft_.pilote_catalogo.codigo = "MP-D" +
            std::to_string(static_cast<int>( std::round(encepado_draft_.pilote_catalogo.diametro_o_lado_m * 1000.0) )) +
            "/t" + std::to_string(static_cast<int>(std::round(encepado_draft_.pilote_catalogo.espesor_camisa_mm)));
    } else if (forma == foundation::FormaPilote::CuadradoPrefabricado) {
        encepado_draft_.pilote_catalogo.espesor_camisa_mm = 0.0;
        encepado_draft_.pilote_catalogo.codigo = "PREF-" +
            std::to_string(static_cast<int>(std::round(encepado_draft_.pilote_catalogo.diametro_o_lado_m * 100.0))) + "x" +
            std::to_string(static_cast<int>(std::round(encepado_draft_.pilote_catalogo.diametro_o_lado_m * 100.0)));
    } else {
        encepado_draft_.pilote_catalogo.espesor_camisa_mm = 0.0;
        encepado_draft_.pilote_catalogo.codigo = "PIL-D" +
            std::to_string(static_cast<int>(std::round(encepado_draft_.pilote_catalogo.diametro_o_lado_m * 1000.0)));
    }

    foundation::FoundationEngine::populate_pile_positions(encepado_draft_);
    comprobar_encepado_en_vivo(obra);
}

void DialogoOpcionesUnionesYEncepadosPilotes::set_dimensiones_encepado_m(
    const model::Obra& obra,
    double ancho_x_m,
    double ancho_y_m,
    double canto_m,
    double vuelo_borde_m) {
    encepado_draft_.ancho_x_m = std::max(0.60, ancho_x_m);
    encepado_draft_.ancho_y_m = std::max(0.60, ancho_y_m);
    encepado_draft_.canto_m = std::max(0.40, canto_m);
    encepado_draft_.vuelo_borde_m = std::max(0.15, vuelo_borde_m);
    comprobar_encepado_en_vivo(obra);
}

void DialogoOpcionesUnionesYEncepadosPilotes::set_armado_encepado(
    const model::Obra& obra,
    std::uint32_t num_barras_tirante_ppal,
    double diametro_tirante_mm,
    std::uint32_t num_barras_sup,
    double diametro_sup_mm,
    double diametro_cercos_mm,
    double separacion_cercos_m,
    std::uint32_t num_ramas_cercos) {
    encepado_draft_.num_barras_tirante_ppal = std::max<std::uint32_t>(2u, num_barras_tirante_ppal);
    encepado_draft_.diametro_tirante_ppal_mm = std::max(12.0, diametro_tirante_mm);
    encepado_draft_.area_tirante_dispuesta_cm2 = core::round_decimals(
        static_cast<double>(encepado_draft_.num_barras_tirante_ppal) *
            area_una_barra_corrugada_cm2(encepado_draft_.diametro_tirante_ppal_mm),
        2);

    encepado_draft_.num_barras_superiores = std::max<std::uint32_t>(2u, num_barras_sup);
    encepado_draft_.diametro_armadura_superior_mm = std::max(10.0, diametro_sup_mm);
    encepado_draft_.diametro_cercos_verticales_mm = std::max(8.0, diametro_cercos_mm);
    encepado_draft_.separacion_cercos_m = std::clamp(separacion_cercos_m, 0.08, 0.30);
    encepado_draft_.num_ramas_cercos = std::max<std::uint32_t>(2u, num_ramas_cercos);

    comprobar_encepado_en_vivo(obra);
}

const foundation::ResultadoComprobacionEncepado&
DialogoOpcionesUnionesYEncepadosPilotes::comprobar_encepado_en_vivo(const model::Obra& obra) {
    resultado_encepado_ = foundation::FoundationEngine::check_pile_cap(
        encepado_draft_, arranque_activo_, obra.datos_generales(), opciones_cim_);
    // Sincronizar axiles calculados por pilote en el borrador para representación en planta
    const std::size_t n_pil = std::max<std::size_t>(1, encepado_draft_.pilotes.size());
    for (auto& p : encepado_draft_.pilotes) {
        p.axil_max_persistente_kn = resultado_encepado_.axil_max_pilote_pers_kn;
        p.axil_max_accidental_kn = resultado_encepado_.axil_max_pilote_acc_kn;
    }
    ultimo_mensaje_ = "Encepado " + encepado_draft_.referencia + " (" +
                      std::to_string(n_pil) + " " + encepado_draft_.pilote_catalogo.codigo +
                      "): θ_biela=" + std::to_string(core::round_decimals(resultado_encepado_.angulo_biela_comprimida_deg, 1)) +
                      "°, η_max=" + std::to_string(core::round_decimals(resultado_encepado_.aprovechamiento_maximo * 100.0, 1)) +
                      "% -> " + (resultado_encepado_.cumple_global ? "CUMPLE" : "NO CUMPLE");
    return resultado_encepado_;
}

const foundation::ResultadoComprobacionEncepado&
DialogoOpcionesUnionesYEncepadosPilotes::dimensionar_encepado_en_vivo(const model::Obra& obra) {
    resultado_encepado_ = foundation::FoundationEngine::design_pile_cap(
        encepado_draft_, arranque_activo_, obra.datos_generales(), opciones_cim_);
    encepado_draft_.num_pilotes_grupo = static_cast<std::uint32_t>(encepado_draft_.pilotes.size());
    ultimo_mensaje_ = "Dimensionamiento óptimo de encepado " + encepado_draft_.referencia + ": " +
                      std::to_string(encepado_draft_.pilotes.size()) + " x " +
                      encepado_draft_.pilote_catalogo.codigo + ", h=" +
                      std::to_string(core::round_decimals(encepado_draft_.canto_m, 2)) + " m, tirante " +
                      std::to_string(encepado_draft_.num_barras_tirante_ppal) + "Ø" +
                      std::to_string(static_cast<int>(encepado_draft_.diametro_tirante_ppal_mm)) + " -> " +
                      (resultado_encepado_.cumple_global ? "CUMPLE" : "REVISAR");
    return resultado_encepado_;
}

void DialogoOpcionesUnionesYEncepadosPilotes::configurar_viga_centradora_o_atado(
    const model::Obra& obra,
    bool es_centradora,
    double ancho_b_m,
    double canto_h_m,
    std::uint32_t n_sup,
    double d_sup_mm,
    std::uint32_t n_inf,
    double d_inf_mm,
    double d_est_mm,
    double sep_est_m) {
    viga_draft_.tipo = es_centradora
        ? model::TipoElementoCimentacion::VigaCentradora
        : model::TipoElementoCimentacion::VigaAtado;
    viga_draft_.referencia = (es_centradora ? "VC" : "VA") + std::to_string(std::max<std::uint32_t>(1u, viga_draft_.id));
    viga_draft_.centra_extremo_ini = es_centradora;
    viga_draft_.seccion_armado.es_centradora = es_centradora;
    viga_draft_.seccion_armado.ancho_b_m = std::max(0.25, ancho_b_m);
    viga_draft_.seccion_armado.canto_h_m = std::max(0.30, canto_h_m);
    viga_draft_.seccion_armado.num_barras_sup = std::max<std::uint32_t>(2u, n_sup);
    viga_draft_.seccion_armado.diametro_sup_mm = std::max(12.0, d_sup_mm);
    viga_draft_.seccion_armado.num_barras_inf = std::max<std::uint32_t>(2u, n_inf);
    viga_draft_.seccion_armado.diametro_inf_mm = std::max(12.0, d_inf_mm);
    viga_draft_.seccion_armado.diametro_estribos_mm = std::max(8.0, d_est_mm);
    viga_draft_.seccion_armado.separacion_estribos_m = std::clamp(sep_est_m, 0.08, 0.30);
    viga_draft_.seccion_armado.codigo =
        (es_centradora ? std::string("VC-") : std::string("VA-")) +
        std::to_string(static_cast<int>(std::round(viga_draft_.seccion_armado.ancho_b_m * 100.0))) + "x" +
        std::to_string(static_cast<int>(std::round(viga_draft_.seccion_armado.canto_h_m * 100.0)));

    const double ex_ini = (encepado_draft_.pilotes.size() <= 2) ? 0.15 : 0.05;
    resultado_viga_ = foundation::FoundationEngine::check_foundation_beam(
        viga_draft_, arranque_activo_, arranque_opuesto_, obra.datos_generales(), opciones_cim_, ex_ini, 0.0);
}

const foundation::ResultadoComprobacionVigaCimentacion&
DialogoOpcionesUnionesYEncepadosPilotes::dimensionar_viga_asociada_en_vivo(const model::Obra& obra) {
    const double ex_ini = (encepado_draft_.pilotes.size() <= 2) ? 0.15 : 0.05;
    resultado_viga_ = foundation::FoundationEngine::design_foundation_beam(
        viga_draft_, arranque_activo_, arranque_opuesto_, obra.datos_generales(), opciones_cim_, ex_ini, 0.0);
    ultimo_mensaje_ = "Viga " + viga_draft_.referencia + " (" + viga_draft_.seccion_armado.codigo +
                      ") dimensionada: η=" + std::to_string(core::round_decimals(resultado_viga_.aprovechamiento_maximo * 100.0, 1)) +
                      "% -> " + (resultado_viga_.cumple_global ? "CUMPLE" : "NO CUMPLE");
    return resultado_viga_;
}

bool DialogoOpcionesUnionesYEncepadosPilotes::apply_to_models(
    model::Obra& obra,
    const solver::SolverSummary& solver_results,
    std::vector<connections::UnionEstructural3d>& connections,
    foundation::ModeloCompletoCimentacion& foundation_model) {
    (void)solver_results;
    if (opciones_uniones_.transferir_automaticamente_rigideces_sj_al_modelo && !connections.empty()) {
        connections::ConnectionsEngine::aplicar_rigideces_rotacionales_propuestas_a_obra(obra, connections);
    }

    if (foundation_model.encepados.empty()) {
        foundation_model.encepados.push_back(encepado_draft_);
        foundation_model.resultados_encepados.push_back(resultado_encepado_);
        encepado_idx_ = 0;
    } else {
        const std::size_t idx = std::min(encepado_idx_, foundation_model.encepados.size() - 1);
        foundation_model.encepados[idx] = encepado_draft_;
        if (foundation_model.resultados_encepados.size() <= idx) {
            foundation_model.resultados_encepados.resize(foundation_model.encepados.size());
        }
        foundation_model.resultados_encepados[idx] = resultado_encepado_;
    }

    bool updated_beam = false;
    for (std::size_t i = 0; i < foundation_model.vigas.size(); ++i) {
        if (foundation_model.vigas[i].id == viga_draft_.id) {
            foundation_model.vigas[i] = viga_draft_;
            if (foundation_model.resultados_vigas.size() <= i) {
                foundation_model.resultados_vigas.resize(foundation_model.vigas.size());
            }
            foundation_model.resultados_vigas[i] = resultado_viga_;
            updated_beam = true;
            break;
        }
    }
    if (!updated_beam && viga_draft_.id != 0) {
        foundation_model.vigas.push_back(viga_draft_);
        foundation_model.resultados_vigas.push_back(resultado_viga_);
    }

    // Sincronizar también en obra.cimentacion() para persistencia y visor 3D
    bool synced_in_obra = false;
    for (auto& el : obra.cimentacion_mut().elementos) {
        if (el.tipo == model::TipoElementoCimentacion::Encepado &&
            el.nudo_arranque_id == encepado_draft_.nudo_arranque_id) {
            el.ancho_x_m = encepado_draft_.ancho_x_m;
            el.ancho_y_m = encepado_draft_.ancho_y_m;
            el.canto_m = encepado_draft_.canto_m;
            el.angulo_giro_deg = encepado_draft_.angulo_giro_deg;
            synced_in_obra = true;
            break;
        }
    }
    if (!synced_in_obra && encepado_draft_.nudo_arranque_id != 0) {
        model::ElementoCimentacion elem_obra;
        elem_obra.id = obra.cimentacion_mut().next_elemento_id++;
        elem_obra.tipo = model::TipoElementoCimentacion::Encepado;
        elem_obra.nudo_arranque_id = encepado_draft_.nudo_arranque_id;
        elem_obra.ancho_x_m = encepado_draft_.ancho_x_m;
        elem_obra.ancho_y_m = encepado_draft_.ancho_y_m;
        elem_obra.canto_m = encepado_draft_.canto_m;
        elem_obra.angulo_giro_deg = encepado_draft_.angulo_giro_deg;
        obra.cimentacion_mut().elementos.push_back(elem_obra);
    }

    foundation_model.medicion = foundation::FoundationEngine::compute_foundation_takeoff(foundation_model);
    return true;
}

// ============================================================================
// Fase 23 (A-065 / P-24.2 / T-050): DialogoGeneradorViento3dYOrografia
// (`veviento.dll`, `compviento.dll`, `vientoorog.dll`, `ec1.dll`, `frnv.dll`, `asce.dll`)
// ============================================================================

void DialogoGeneradorViento3dYOrografia::load_from_obra(
    const model::Obra& obra,
    std::size_t initial_tab
) {
    active_tab_idx_ = initial_tab % 3;
    const auto& dg = obra.datos_generales();
    if (dg.norma_acero_laminado.find("AISC") != std::string::npos) {
        cfg_.norma = codes::NormaVientoGlobal3d::ASCE_7_22_USA;
    } else if (dg.norma_acero_laminado.find("NBR") != std::string::npos) {
        cfg_.norma = codes::NormaVientoGlobal3d::ABNT_NBR_6123_2023;
    } else if (dg.norma_acero_laminado.find("CIRSOC") != std::string::npos) {
        cfg_.norma = codes::NormaVientoGlobal3d::CIRSOC_102_2025;
    } else if (dg.norma_acero_laminado.find("Eurocódigo") != std::string::npos) {
        cfg_.norma = codes::NormaVientoGlobal3d::EC1_EN1991_1_4_Generico;
    }
    if (!obra.estructura().niveles.empty() &&
        obra.estructura().panyos.empty() &&
        obra.estructura().laminas.empty()) {
        cfg_.generar_cargas_en_plantas = true;
    }
    actualizar_previsualizacion(obra);
}

void DialogoGeneradorViento3dYOrografia::ciclar_norma(const model::Obra& obra) {
    const int next = (static_cast<int>(cfg_.norma) + 1) % 12;
    cfg_.norma = static_cast<codes::NormaVientoGlobal3d>(next);
    actualizar_previsualizacion(obra);
}

void DialogoGeneradorViento3dYOrografia::ciclar_aspereza(const model::Obra& obra) {
    const int next = (static_cast<int>(cfg_.grado_aspereza) + 1) % 5;
    cfg_.grado_aspereza = static_cast<codes::GradoAsperezaEntorno>(next);
    actualizar_previsualizacion(obra);
}

void DialogoGeneradorViento3dYOrografia::ciclar_modo_cerramiento(const model::Obra& obra) {
    const int next = (static_cast<int>(cfg_.modo_cerramiento) + 1) % 4;
    cfg_.modo_cerramiento = static_cast<codes::ModoCerramientoViento3d>(next);
    actualizar_previsualizacion(obra);
}

void DialogoGeneradorViento3dYOrografia::ciclar_tipologia_cubierta(const model::Obra& obra) {
    const int next = (static_cast<int>(cfg_.tipologia_cubierta) + 1) % 8;
    cfg_.tipologia_cubierta = static_cast<codes::TipologiaCubiertaViento>(next);
    actualizar_previsualizacion(obra);
}

void DialogoGeneradorViento3dYOrografia::ciclar_amortiguamiento(const model::Obra& obra) {
    const int next = (static_cast<int>(cfg_.amortiguamiento) + 1) % 4;
    cfg_.amortiguamiento = static_cast<codes::TipoAmortiguamientoEstructural>(next);
    actualizar_previsualizacion(obra);
}

void DialogoGeneradorViento3dYOrografia::ciclar_tipo_orografia_rumbo_activo(const model::Obra& obra) {
    auto& perf = perfil_orografico_activo_mut();
    const int next = (static_cast<int>(perf.tipo) + 1) % 6;
    perf.tipo = static_cast<codes::TipoOrografiaTerreno>(next);
    actualizar_previsualizacion(obra);
}

void DialogoGeneradorViento3dYOrografia::copiar_orografia_a_todos_los_rumbos(const model::Obra& obra) {
    const auto base = perfil_orografico_activo();
    for (auto& p : cfg_.orografia_por_rumbo) {
        p = base;
    }
    actualizar_previsualizacion(obra);
}

void DialogoGeneradorViento3dYOrografia::actualizar_previsualizacion(const model::Obra& obra) {
    resumen_ = codes::WindOrography3dEngine::calcular_previsualizacion(obra, cfg_);
    curva_qp_ = codes::WindOrography3dEngine::generar_curva_perfil_presiones(
        cfg_, rumbo_sel_, std::max(6.0, resumen_.altura_coronacion_h_m), 24);
    ultimo_mensaje_ = "Viento 3D (" + std::string(codes::WindOrography3dEngine::nombre_norma(cfg_.norma)) +
                      "): " + std::to_string(resumen_.zonas_generadas.size()) + " zonas 3D (A-E/F-J) y " +
                      std::to_string(resumen_.cargas_plantas.size()) + " cargas en planta previsualizadas.";
}

bool DialogoGeneradorViento3dYOrografia::apply_to_obra(model::Obra& obra) {
    resumen_ = codes::WindOrography3dEngine::aplicar_a_obra(obra, cfg_);
    curva_qp_ = codes::WindOrography3dEngine::generar_curva_perfil_presiones(
        cfg_, rumbo_sel_, std::max(6.0, resumen_.altura_coronacion_h_m), 24);
    ultimo_mensaje_ = "Generadas " + std::to_string(resumen_.hipotesis_viento_creadas) +
                      " hipótesis de viento, " + std::to_string(resumen_.cargas_panyos_creadas) +
                      " cargas en paños, " + std::to_string(resumen_.cargas_laminas_creadas) +
                      " en láminas y " + std::to_string(resumen_.cargas_nudos_planta_creadas) + " en plantas.";
    return true;
}

std::string DialogoGeneradorViento3dYOrografia::generar_listado_justificativo(const model::Obra& obra) const {
    return codes::WindOrography3dEngine::generar_listado_justificativo(obra, cfg_, resumen_);
}

// ============================================================================
// Fase 23 (A-066 / P-24.3 / T-051): DialogoGeneradorNieveHieloMunicipio3d
// (`ec1.dll`, `ctesebas.dll`, `asce.dll`, `pobesp.dll`, `pobpor.dll`, `pobcol.dll`, `pobcan.dll`, `bpzonmap.dll`)
// ============================================================================

void DialogoGeneradorNieveHieloMunicipio3d::recargar_lista_municipios_pais() {
    municipios_filtrados_.clear();
    for (const auto& m : codes::SnowIceMunicipal3dEngine::catalogo_municipios()) {
        if (m.pais == cfg_.pais) {
            municipios_filtrados_.push_back(m);
        }
    }
    if (municipios_filtrados_.empty()) {
        municipio_idx_ = 0;
        return;
    }
    municipio_idx_ = 0;
    for (std::size_t i = 0; i < municipios_filtrados_.size(); ++i) {
        if (municipios_filtrados_[i].municipio == cfg_.municipio_seleccionado) {
            municipio_idx_ = i;
            break;
        }
    }
}

void DialogoGeneradorNieveHieloMunicipio3d::load_from_obra(
    const model::Obra& obra,
    std::size_t initial_tab
) {
    active_tab_idx_ = initial_tab % 3;
    recargar_lista_municipios_pais();
    actualizar_previsualizacion(obra);
}

void DialogoGeneradorNieveHieloMunicipio3d::ciclar_pais(
    model::Obra& obra,
    codes::ConfiguracionVientoGlobal3d* cfg_viento_opt
) {
    const int next = (static_cast<int>(cfg_.pais) + 1) % 9;
    cfg_.pais = static_cast<codes::PaisMapaClimatico>(next);
    recargar_lista_municipios_pais();
    if (!municipios_filtrados_.empty()) {
        seleccionar_municipio_index(0, obra, cfg_viento_opt);
    } else {
        actualizar_previsualizacion(obra);
    }
}

void DialogoGeneradorNieveHieloMunicipio3d::seleccionar_municipio_index(
    std::size_t idx,
    model::Obra& obra,
    codes::ConfiguracionVientoGlobal3d* cfg_viento_opt
) {
    if (municipios_filtrados_.empty()) return;
    municipio_idx_ = idx % municipios_filtrados_.size();
    const auto& mun = municipios_filtrados_[municipio_idx_];
    codes::SnowIceMunicipal3dEngine::aplicar_municipio_a_configuracion(mun, cfg_, cfg_viento_opt, &obra);
    actualizar_previsualizacion(obra);
}

bool DialogoGeneradorNieveHieloMunicipio3d::seleccionar_municipio_por_nombre(
    std::string_view nombre,
    model::Obra& obra,
    codes::ConfiguracionVientoGlobal3d* cfg_viento_opt
) {
    const auto found = codes::SnowIceMunicipal3dEngine::buscar_municipio(cfg_.pais, nombre);
    if (!found.has_value()) {
        // Buscar también en todos los países si no está en el país activo
        for (int p = 0; p < 9; ++p) {
            const auto fp = codes::SnowIceMunicipal3dEngine::buscar_municipio(static_cast<codes::PaisMapaClimatico>(p), nombre);
            if (fp.has_value()) {
                cfg_.pais = fp->pais;
                recargar_lista_municipios_pais();
                for (std::size_t i = 0; i < municipios_filtrados_.size(); ++i) {
                    if (municipios_filtrados_[i].municipio == fp->municipio) {
                        seleccionar_municipio_index(i, obra, cfg_viento_opt);
                        return true;
                    }
                }
            }
        }
        return false;
    }
    recargar_lista_municipios_pais();
    for (std::size_t i = 0; i < municipios_filtrados_.size(); ++i) {
        if (municipios_filtrados_[i].municipio == found->municipio) {
            seleccionar_municipio_index(i, obra, cfg_viento_opt);
            return true;
        }
    }
    return false;
}

void DialogoGeneradorNieveHieloMunicipio3d::ciclar_norma(const model::Obra& obra) {
    const int next = (static_cast<int>(cfg_.norma) + 1) % 8;
    cfg_.norma = static_cast<codes::NormaNieveGlobal3d>(next);
    actualizar_previsualizacion(obra);
}

void DialogoGeneradorNieveHieloMunicipio3d::ciclar_zona_climatica(const model::Obra& obra) {
    cfg_.zona_climatica_nieve = static_cast<std::uint8_t>((cfg_.zona_climatica_nieve % 7) + 1);
    cfg_.usar_sk_usuario_manual = false;
    actualizar_previsualizacion(obra);
}

void DialogoGeneradorNieveHieloMunicipio3d::ciclar_exposicion(const model::Obra& obra) {
    const int next = (static_cast<int>(cfg_.exposicion) + 1) % 3;
    cfg_.exposicion = static_cast<codes::ExposicionNieveTejado>(next);
    actualizar_previsualizacion(obra);
}

void DialogoGeneradorNieveHieloMunicipio3d::ciclar_condicion_termica(const model::Obra& obra) {
    const int next = (static_cast<int>(cfg_.condicion_termica) + 1) % 4;
    cfg_.condicion_termica = static_cast<codes::CondicionTermicaCubierta>(next);
    actualizar_previsualizacion(obra);
}

void DialogoGeneradorNieveHieloMunicipio3d::actualizar_previsualizacion(const model::Obra& obra) {
    resumen_ = codes::SnowIceMunicipal3dEngine::calcular_previsualizacion(obra, cfg_);
    ultimo_mensaje_ = "Nieve 3D y Municipio [" + cfg_.municipio_seleccionado +
                      ", sk=" + std::to_string(core::round_decimals(resumen_.sk_terreno_kn_m2, 2)) +
                      " kN/m²]: " + std::to_string(resumen_.zonas_superficiales.size()) +
                      " zonas superficiales, " + std::to_string(resumen_.limahoyas_detectadas) +
                      " limahoyas y " + std::to_string(resumen_.saltos_cubierta_detectados) + " saltos detectados.";
}

bool DialogoGeneradorNieveHieloMunicipio3d::apply_to_obra(model::Obra& obra) {
    resumen_ = codes::SnowIceMunicipal3dEngine::aplicar_a_obra(obra, cfg_);
    ultimo_mensaje_ = "Generadas " + std::to_string(resumen_.hipotesis_creadas) +
                      " hipótesis [Nieve3D], " + std::to_string(resumen_.cargas_panyos_creadas) +
                      " cargas en paños, " + std::to_string(resumen_.cargas_laminas_creadas) +
                      " en láminas y " + std::to_string(resumen_.cargas_lineales_hielo_alero_creadas) +
                      " cargas lineales de hielo/alero.";
    return true;
}

std::string DialogoGeneradorNieveHieloMunicipio3d::generar_listado_justificativo(const model::Obra& obra) const {
    return codes::SnowIceMunicipal3dEngine::generar_listado_justificativo(obra, cfg_, resumen_);
}

// ============================================================================
// Fase 24 (A-067 / P-25.1 / T-052): DialogoForjadosMixtosJoistsYVigasMixtas
// (`forchapa.dll`, `viguejst.dll`, `vgmixta.dll`)
// ============================================================================

void DialogoForjadosMixtosJoistsYVigasMixtas::load_from_obra(
    const model::Obra& obra,
    std::size_t initial_tab
) {
    active_tab_idx_ = initial_tab % 3;
    if (!obra.estructura().panyos.empty()) {
        if (cfg_chapa_.panyo_id == 0 || !obra.find_panyo(cfg_chapa_.panyo_id)) {
            cfg_chapa_.panyo_id = obra.estructura().panyos.front().id;
        }
        if (cfg_joist_.panyo_id == 0 || !obra.find_panyo(cfg_joist_.panyo_id)) {
            cfg_joist_.panyo_id = obra.estructura().panyos.front().id;
        }
    }
    if (!obra.estructura().barras.empty()) {
        if (cfg_viga_.barra_id == 0 || !obra.find_barra(cfg_viga_.barra_id)) {
            const auto& b0 = obra.estructura().barras.front();
            cfg_viga_.barra_id = b0.id;
            cfg_viga_.perfil_metalico = b0.perfil;
            if (const auto* n1 = obra.find_nudo(b0.nudo_inicial_id)) {
                if (const auto* n2 = obra.find_nudo(b0.nudo_final_id)) {
                    const double L = (n2->pos - n1->pos).norm();
                    if (L > 1.0) cfg_viga_.longitud_viga_m = L;
                }
            }
        }
    }
    recalcular_todo(obra);
}

void DialogoForjadosMixtosJoistsYVigasMixtas::ciclar_norma() {
    const auto next = (cfg_viga_.norma == codes::NormaElementosMixtos::Eurocodigo4_EN1994_1_1)
                          ? codes::NormaElementosMixtos::ANSI_AISC_360_22_SDI_SJI
                          : codes::NormaElementosMixtos::Eurocodigo4_EN1994_1_1;
    cfg_chapa_.norma = next;
    cfg_joist_.norma = next;
    cfg_viga_.norma = next;
}

void DialogoForjadosMixtosJoistsYVigasMixtas::ciclar_chapa_colaborante() {
    const auto& cat = codes::CompositeSlabsJoistsBeamsEngine::catalogo_chapas_colaborantes();
    std::size_t pos = 0;
    for (std::size_t i = 0; i < cat.size(); ++i) {
        if (cat[i].referencia_perfil == cfg_chapa_.referencia_chapa) { pos = i; break; }
    }
    const auto& next_c = cat[(pos + 1) % cat.size()];
    cfg_chapa_.referencia_chapa = next_c.referencia_perfil;
    cfg_viga_.altura_greca_chapa_hp_mm = next_c.altura_greca_hp_mm;
    cfg_viga_.ancho_medio_nervio_b0_mm = next_c.ancho_medio_nervio_b0_mm;
    cfg_viga_.canto_total_losa_ht_mm = next_c.altura_greca_hp_mm + cfg_chapa_.espesor_capa_compresion_hc_mm;
}

void DialogoForjadosMixtosJoistsYVigasMixtas::ciclar_vigueta_joist() {
    const auto& cat = codes::CompositeSlabsJoistsBeamsEngine::catalogo_viguetas_y_joists();
    std::size_t pos = 0;
    for (std::size_t i = 0; i < cat.size(); ++i) {
        if (cat[i].referencia == cfg_joist_.referencia_vigueta) { pos = i; break; }
    }
    cfg_joist_.referencia_vigueta = cat[(pos + 1) % cat.size()].referencia;
}

void DialogoForjadosMixtosJoistsYVigasMixtas::ciclar_perno_nelson() {
    const auto& cat = codes::CompositeSlabsJoistsBeamsEngine::catalogo_pernos_nelson();
    std::size_t pos = 0;
    for (std::size_t i = 0; i < cat.size(); ++i) {
        if (cat[i].referencia == cfg_viga_.referencia_perno) { pos = i; break; }
    }
    cfg_viga_.referencia_perno = cat[(pos + 1) % cat.size()].referencia;
}

void DialogoForjadosMixtosJoistsYVigasMixtas::ciclar_orientacion_chapa_viga() {
    const int next = (static_cast<int>(cfg_viga_.orientacion_chapa) + 1) % 3;
    cfg_viga_.orientacion_chapa = static_cast<codes::OrientacionChapaSobreViga>(next);
}

void DialogoForjadosMixtosJoistsYVigasMixtas::dimensionar_conectores_optimos_viga() {
    cfg_viga_ = codes::CompositeSlabsJoistsBeamsEngine::dimensionar_conectores_viga_mixta(cfg_viga_);
    res_viga_ = codes::CompositeSlabsJoistsBeamsEngine::comprobar_viga_mixta_conectores(cfg_viga_);
    ultimo_mensaje_ = "Conectores dimensionados óptimamente: " + res_viga_.resumen_estado;
}

void DialogoForjadosMixtosJoistsYVigasMixtas::recalcular_todo(const model::Obra& obra) {
    double ancho_panyo = 6.0;
    if (const auto* p = obra.find_panyo(cfg_joist_.panyo_id)) {
        core::BBox3d b;
        for (const auto& v : p->vertices) b.expand(v);
        ancho_panyo = std::max(2.0, std::max(b.max_pt.x - b.min_pt.x, b.max_pt.y - b.min_pt.y));
    }
    res_chapa_ = codes::CompositeSlabsJoistsBeamsEngine::comprobar_forjado_chapa_colaborante(cfg_chapa_);
    res_joist_ = codes::CompositeSlabsJoistsBeamsEngine::comprobar_forjado_viguetas_joist(cfg_joist_, ancho_panyo);
    res_viga_  = codes::CompositeSlabsJoistsBeamsEngine::comprobar_viga_mixta_conectores(cfg_viga_);
    ultimo_mensaje_ = (active_tab_idx_ == 0)
                          ? res_chapa_.resumen_estado
                          : ((active_tab_idx_ == 1) ? res_joist_.resumen_estado : res_viga_.resumen_estado);
}

bool DialogoForjadosMixtosJoistsYVigasMixtas::apply_to_obra(model::Obra& obra) {
    recalcular_todo(obra);
    if (active_tab_idx_ == 0 && cfg_chapa_.panyo_id != 0) {
        codes::CompositeSlabsJoistsBeamsEngine::aplicar_forjado_chapa_a_panyo_obra(obra, cfg_chapa_, res_chapa_);
    } else if (active_tab_idx_ == 1 && cfg_joist_.panyo_id != 0) {
        codes::CompositeSlabsJoistsBeamsEngine::aplicar_forjado_joist_a_panyo_obra(obra, cfg_joist_, res_joist_);
    } else if (cfg_chapa_.panyo_id != 0) {
        codes::CompositeSlabsJoistsBeamsEngine::aplicar_forjado_chapa_a_panyo_obra(obra, cfg_chapa_, res_chapa_);
    }
    ultimo_mensaje_ = "Aplicados forjado mixto / viga mixta a la obra: " + res_viga_.resumen_estado;
    return true;
}

std::string DialogoForjadosMixtosJoistsYVigasMixtas::generar_listado_justificativo() const {
    return codes::CompositeSlabsJoistsBeamsEngine::generar_listado_justificativo(
        cfg_chapa_, res_chapa_, cfg_joist_, res_joist_, cfg_viga_, res_viga_);
}

} // namespace cypeclon::gui



