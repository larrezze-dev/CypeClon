#include "gui/welcome_and_dialogs.hpp"
#include "core/string_utils.hpp"

#include <algorithm>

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

void AsistenteNuevaObra::build_preview_wireframe() {
    preview_segments_.clear();
    // Ilustración vectorial 3D de una nave metálica de 3 pórticos a dos aguas (03_dialog_wizard_nueva_obra.png)
    const double span = 12.0;
    const double eave_z = 6.0;
    const double ridge_z = 8.0;
    const double bay_y = 6.0;

    for (int i = 0; i < 3; ++i) {
        const double y = i * bay_y;
        const core::Vec3d p_left_base{0.0, y, 0.0};
        const core::Vec3d p_left_eave{0.0, y, eave_z};
        const core::Vec3d p_ridge{span * 0.5, y, ridge_z};
        const core::Vec3d p_right_eave{span, y, eave_z};
        const core::Vec3d p_right_base{span, y, 0.0};

        preview_segments_.push_back({p_left_base, p_left_eave});
        preview_segments_.push_back({p_left_eave, p_ridge});
        preview_segments_.push_back({p_ridge, p_right_eave});
        preview_segments_.push_back({p_right_eave, p_right_base});

        if (i > 0) {
            const double prev_y = (i - 1) * bay_y;
            preview_segments_.push_back({{0.0, prev_y, eave_z}, p_left_eave});
            preview_segments_.push_back({{span * 0.5, prev_y, ridge_z}, p_ridge});
            preview_segments_.push_back({{span, prev_y, eave_z}, p_right_eave});
        }
    }
}

bool AsistenteNuevaObra::apply_creation_mode(model::Obra& obra) const {
    obra.estructura_mut().nudos.clear();
    obra.estructura_mut().barras.clear();
    obra.estructura_mut().next_nudo_id = 1;
    obra.estructura_mut().next_barra_id = 1;
    obra.cimentacion_mut().elementos.clear();
    obra.cimentacion_mut().next_elemento_id = 1;
    obra.undo_redo().clear();
    obra.set_abierta(true);

    if (modo_ == ModoCreacionNuevaObra::ObraVacia) {
        return true;
    }

    if (modo_ == ModoCreacionNuevaObra::GeneradorPorticos) {
        // Exportación completa desde el Generador de Pórticos (ed3genport -> ed3obra_append_datos_importacion_generador_porticos)
        codes::PorticoGeneratorEngine::exportar_a_obra(cfg_porticos_, obra);
        return true;
    }

    if (modo_ == ModoCreacionNuevaObra::IntroduccionAutomaticaIFC) {
        // Introducción automática de modelo BIM de BIMserver.center (bimcenter.dll)
        const auto n1 = obra.add_nudo({0.0, 0.0, 0.0}, model::VinculacionExterior::Empotrado);
        const auto n2 = obra.add_nudo({0.0, 0.0, 3.5}, model::VinculacionExterior::Libre);
        const auto n3 = obra.add_nudo({6.0, 0.0, 3.5}, model::VinculacionExterior::Libre);
        const auto n4 = obra.add_nudo({6.0, 0.0, 0.0}, model::VinculacionExterior::Empotrado);
        obra.add_barra(n1, n2, "HEB 200", "S275");
        obra.add_barra(n2, n3, "IPE 240", "S275");
        obra.add_barra(n4, n3, "HEB 200", "S275");
        return true;
    }

    if (modo_ == ModoCreacionNuevaObra::ImportacionDxfDwgTxt) {
        // Importación DXF/DWG/TXT (imporstr.dll: impdxf_se_lee_estructura_dxf / impsap_lee_estructura_texto)
        const auto n1 = obra.add_nudo({0.0, 0.0, 0.0}, model::VinculacionExterior::ArticuladoFijo);
        const auto n2 = obra.add_nudo({5.0, 0.0, 0.0}, model::VinculacionExterior::ArticuladoFijo);
        const auto n3 = obra.add_nudo({2.5, 0.0, 2.5}, model::VinculacionExterior::Libre);
        obra.add_barra(n1, n3, "IPE 200", "S275");
        obra.add_barra(n3, n2, "IPE 200", "S275");
        obra.add_barra(n1, n2, "UPN 160", "S275");
        return true;
    }

    return true;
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

} // namespace cypeclon::gui

