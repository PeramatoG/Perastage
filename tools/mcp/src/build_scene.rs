use schemars::JsonSchema;
use serde::{Deserialize, Serialize};

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct BuildAsset {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    pub kind: String,
    pub asset_id: String,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct BuildAssets {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    pub kind: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub search: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub offset: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub limit: Option<i64>,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct BuildAssign {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    pub context: String,
    pub kind: String,
    pub uuid: String,
    pub kinds: Vec<String>,
    pub uuids: Vec<String>,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct BuildContext {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct BuildDefinitionCreate {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    pub context: String,
    pub kind: String,
    pub name: String,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct BuildDefinitionRename {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    pub context: String,
    pub kind: String,
    pub uuid: String,
    pub name: String,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct BuildFixturesCreate {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    pub context: String,
    pub names: Vec<String>,
    pub poses: Vec<f64>,
    pub layer_uuid: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub class_uuid: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub position_uuid: Option<String>,
    pub asset_id: String,
    pub mode: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub fixture_ids: Option<Vec<i64>>,
    pub preview_token: String,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct BuildFixturesPreview {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    pub context: String,
    pub names: Vec<String>,
    pub poses: Vec<f64>,
    pub layer_uuid: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub class_uuid: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub position_uuid: Option<String>,
    pub asset_id: String,
    pub mode: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub fixture_ids: Option<Vec<i64>>,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct BuildGroupAdd {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    pub context: String,
    pub group_uuid: String,
    pub kinds: Vec<String>,
    pub uuids: Vec<String>,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct BuildGroupCreate {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    pub context: String,
    pub name: String,
    pub kinds: Vec<String>,
    pub uuids: Vec<String>,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct BuildGroupRemove {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    pub context: String,
    pub group_uuid: String,
    pub kinds: Vec<String>,
    pub uuids: Vec<String>,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct BuildGroupUngroup {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    pub context: String,
    pub group_uuid: String,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct BuildMembership {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    pub kind: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub offset: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub limit: Option<i64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub member_offset: Option<i64>,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct BuildPipesCreate {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    pub context: String,
    pub names: Vec<String>,
    pub poses: Vec<f64>,
    pub layer_uuid: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub class_uuid: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub position_uuid: Option<String>,
    pub length_mm: f64,
    pub diameter_mm: f64,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub wall_mm: Option<f64>,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct BuildPipesResize {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    pub context: String,
    pub uuids: Vec<String>,
    pub length_mm: f64,
    pub diameter_mm: f64,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub wall_mm: Option<f64>,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct BuildProperties {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    pub kinds: Vec<String>,
    pub uuids: Vec<String>,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct BuildRename {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    pub context: String,
    pub kinds: Vec<String>,
    pub uuids: Vec<String>,
    pub names: Vec<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub functions: Option<Vec<String>>,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct BuildRunCreate {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    pub context: String,
    pub names: Vec<String>,
    pub poses: Vec<f64>,
    pub layer_uuid: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub class_uuid: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub position_uuid: Option<String>,
    pub length_mm: f64,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub asset_ids: Option<Vec<String>>,
    pub preview_token: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub accept_generic: Option<bool>,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct BuildRunPreview {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    pub context: String,
    pub names: Vec<String>,
    pub poses: Vec<f64>,
    pub layer_uuid: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub class_uuid: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub position_uuid: Option<String>,
    pub length_mm: f64,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub asset_ids: Option<Vec<String>>,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct BuildScreensCreate {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    pub context: String,
    pub names: Vec<String>,
    pub poses: Vec<f64>,
    pub layer_uuid: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub class_uuid: Option<String>,
    pub width_mm: f64,
    pub height_mm: f64,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub depth_mm: Option<f64>,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct BuildTrussesCreate {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    pub context: String,
    pub names: Vec<String>,
    pub poses: Vec<f64>,
    pub layer_uuid: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub class_uuid: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub position_uuid: Option<String>,
    pub asset_id: String,
    pub preview_token: String,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct BuildTrussesPreview {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    pub context: String,
    pub names: Vec<String>,
    pub poses: Vec<f64>,
    pub layer_uuid: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub class_uuid: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub position_uuid: Option<String>,
    pub asset_id: String,
}
