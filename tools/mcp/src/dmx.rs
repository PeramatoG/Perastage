use schemars::JsonSchema;
use serde::{Deserialize, Serialize};

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(rename_all = "snake_case")]
pub enum Scope {
    Global,
    Selection,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct AutoApply {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    pub fixture_uuids: Vec<String>,
    pub scope: Scope,
    /// Global only. Defaults to 1.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub start_universe: Option<u32>,
    /// Global only. Defaults to 1.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub start_channel: Option<u16>,
    pub preview_token: String,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct AutoPreview {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub fixture_uuids: Option<Vec<String>>,
    pub scope: Scope,
    /// Global only. Defaults to 1.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub start_universe: Option<u32>,
    /// Global only. Defaults to 1.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub start_channel: Option<u16>,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct ModeUpdate {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    pub fixture_uuids: Vec<String>,
    pub modes: Vec<String>,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct ModeQuery {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    pub fixture_uuids: Vec<String>,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct PatchFilter {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub fixture_uuids: Option<Vec<String>>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub universe: Option<u32>,
}

#[derive(Debug, Deserialize, Serialize, JsonSchema)]
#[serde(deny_unknown_fields)]
pub struct PatchUpdate {
    #[serde(skip_serializing)]
    pub port: Option<u16>,
    pub fixture_uuids: Vec<String>,
    /// One universe.channel string per fixture, or an empty string to clear.
    pub addresses: Vec<String>,
}
