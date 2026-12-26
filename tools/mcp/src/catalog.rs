use schemars::JsonSchema;
use serde::{Deserialize, Serialize};

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct CatalogJob {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    /// Latest job identifier.
    pub job_id: String,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct CatalogRid {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    /// Decimal Share revision ID as text.
    pub rid: String,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct CatalogRank {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    /// Exact active fixture UUID instead of standalone identity.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub fixture_uuid: Option<String>,
    /// Manufacturer name.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub manufacturer: Option<String>,
    /// Fixture model.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub model: Option<String>,
    /// Requested DMX mode.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub mode: Option<String>,
    /// Known footprint in channels, 1 to 512.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub footprint: Option<u32>,
    /// Page or ranking limit, 1 to 20.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub limit: Option<u32>,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct CatalogEmpty {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct CatalogSearch {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    /// General search terms.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub general: Option<String>,
    /// Manufacturer name.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub manufacturer: Option<String>,
    /// Fixture model.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub model: Option<String>,
    /// Zero-based result offset.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub offset: Option<u32>,
    /// Page or ranking limit, 1 to 20.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub limit: Option<u32>,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct CatalogReplaceApply {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    /// One to 256 unique active fixture UUIDs.
    pub fixture_uuids: Vec<String>,
    /// Last downloaded Share revision ID.
    pub rid: String,
    /// Exact package mode name.
    pub mode: String,
    /// Token for this exact batch and scene.
    pub preview_token: String,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct CatalogReplacePreview {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    /// One to 256 unique active fixture UUIDs.
    pub fixture_uuids: Vec<String>,
    /// Last downloaded Share revision ID.
    pub rid: String,
    /// Exact package mode name.
    pub mode: String,
}
