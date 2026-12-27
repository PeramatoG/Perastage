use crate::arguments::{
    BatchTransformArgs, InspectionArgs, LiveArgs, ObjectGetArgs, PositionArgs, RotationArgs,
    SelectionObjectKind, SelectionOperationKind, SelectionUpdateArgs, TransformSpace,
};
use crate::backend::{CliBackend, args};
use crate::build_scene::*;
use crate::catalog::*;
use crate::dmx::*;
use rmcp::handler::server::wrapper::Parameters;
use rmcp::model::CallToolResult;
use rmcp::{ErrorData as McpError, tool, tool_router};
use serde::Serialize;
use serde_json::to_value;
use std::ffi::OsString;
use std::sync::Arc;
use tokio_util::sync::CancellationToken;

#[derive(Clone)]
pub struct PerastageMcp {
    backend: Arc<dyn CliBackend>,
}

impl PerastageMcp {
    pub fn new(backend: impl CliBackend) -> Self {
        Self {
            backend: Arc::new(backend),
        }
    }

    async fn run(
        &self,
        cancel: CancellationToken,
        arguments: Vec<OsString>,
    ) -> Result<CallToolResult, McpError> {
        let response = self.backend.invoke(&arguments, cancel).await;
        // Large inspection reports also need JSON encoding for MCP text content.
        tokio::task::spawn_blocking(move || {
            let success = response.success;
            let structured = to_value(response)
                .map_err(|error| McpError::internal_error(error.to_string(), None))?;
            Ok(if success {
                CallToolResult::structured(structured)
            } else {
                CallToolResult::structured_error(structured)
            })
        })
        .await
        .map_err(|error| McpError::internal_error(error.to_string(), None))?
    }

    async fn live(
        &self,
        cancel: CancellationToken,
        operation: &str,
        value: &str,
        port: Option<u16>,
    ) -> Result<CallToolResult, McpError> {
        let mut arguments = args(&["live", operation, value]);
        append_port(&mut arguments, port);
        self.run(cancel, arguments).await
    }

    async fn inspect(
        &self,
        cancel: CancellationToken,
        path: String,
        extension: &str,
    ) -> Result<CallToolResult, McpError> {
        if !path.to_ascii_lowercase().ends_with(extension) {
            return Err(McpError::invalid_params(
                format!("Expected a {extension} package path."),
                None,
            ));
        }
        self.run(cancel, vec!["inspect".into(), path.into(), "--json".into()])
            .await
    }

    async fn live_structured(
        &self,
        cancel: CancellationToken,
        operation: &str,
        id: &str,
        input: impl Serialize,
        port: Option<u16>,
    ) -> Result<CallToolResult, McpError> {
        let serialized = serde_json::to_string(&input)
            .map_err(|error| McpError::internal_error(error.to_string(), None))?;
        let mut arguments = args(&["live", operation, id, "--args", &serialized]);
        append_port(&mut arguments, port);
        self.run(cancel, arguments).await
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::arguments::{Axis, TransformSpace};
    use crate::backend::CliResponse;
    use serde_json::json;
    use std::sync::{Arc, Mutex};

    #[derive(Clone)]
    struct RecordingBackend {
        calls: Arc<Mutex<Vec<Vec<OsString>>>>,
        response: CliResponse,
    }

    impl CliBackend for RecordingBackend {
        fn invoke<'a>(
            &'a self,
            arguments: &'a [OsString],
            _: CancellationToken,
        ) -> crate::backend::ResponseFuture<'a> {
            self.calls.lock().unwrap().push(arguments.to_vec());
            Box::pin(std::future::ready(CliResponse {
                success: self.response.success,
                exit_code: self.response.exit_code,
                result: self.response.result.clone(),
                stderr: self.response.stderr.clone(),
            }))
        }
    }

    pub(super) fn server(success: bool) -> (PerastageMcp, Arc<Mutex<Vec<Vec<OsString>>>>) {
        let calls = Arc::new(Mutex::new(Vec::new()));
        let backend = RecordingBackend {
            calls: calls.clone(),
            response: CliResponse {
                success,
                exit_code: Some(if success { 0 } else { 4 }),
                result: json!({"ok": success, "diagnostics": [{"code": "test"}]}),
                stderr: if success {
                    String::new()
                } else {
                    "live unavailable".into()
                },
            },
        };
        (PerastageMcp::new(backend), calls)
    }

    #[test]
    fn discovery_lists_only_the_explicit_typed_surface() {
        let (_server, _) = server(true);
        let tools = PerastageMcp::tool_router().list_all();
        let names: Vec<_> = tools.iter().map(|tool| tool.name.as_ref()).collect();
        assert_eq!(
            names,
            [
                "discover_capabilities",
                "inspect_gdtf",
                "inspect_mvr",
                "live_autopatch_apply",
                "live_autopatch_preview",
                "live_batch_transform",
                "live_build_asset",
                "live_build_assets",
                "live_build_assign",
                "live_build_context",
                "live_build_definition_create",
                "live_build_definition_rename",
                "live_build_fixtures_create",
                "live_build_fixtures_preview",
                "live_build_group_add",
                "live_build_group_create",
                "live_build_group_remove",
                "live_build_group_ungroup",
                "live_build_membership",
                "live_build_pipes_create",
                "live_build_pipes_resize",
                "live_build_properties",
                "live_build_rename",
                "live_build_run_create",
                "live_build_run_preview",
                "live_build_screens_create",
                "live_build_trusses_create",
                "live_build_trusses_preview",
                "live_current_selection",
                "live_fixture_mode",
                "live_fixture_modes",
                "live_gdtf_cancel",
                "live_gdtf_download",
                "live_gdtf_job",
                "live_gdtf_rank",
                "live_gdtf_refresh",
                "live_gdtf_replace_apply",
                "live_gdtf_replace_preview",
                "live_gdtf_revision",
                "live_gdtf_search",
                "live_gdtf_status",
                "live_groups_list",
                "live_layers_list",
                "live_object_get",
                "live_objects_list",
                "live_patch_status",
                "live_patch_update",
                "live_patch_validate",
                "live_position_transform",
                "live_rotation_transform",
                "live_scene_summary",
                "live_selection_clear",
                "live_selection_update",
            ]
        );
        for tool in tools {
            let (read_only, destructive, idempotent) = match tool.name.as_ref() {
                "discover_capabilities"
                | "inspect_gdtf"
                | "inspect_mvr"
                | "live_current_selection"
                | "live_groups_list"
                | "live_layers_list"
                | "live_object_get"
                | "live_objects_list"
                | "live_autopatch_preview"
                | "live_fixture_modes"
                | "live_patch_status"
                | "live_patch_validate"
                | "live_scene_summary" => (true, false, true),
                "live_gdtf_cancel" => (false, false, false),
                "live_gdtf_download" => (false, false, false),
                "live_gdtf_job" => (true, false, true),
                "live_gdtf_rank" => (true, false, false),
                "live_gdtf_refresh" => (false, false, false),
                "live_gdtf_replace_apply" => (false, false, false),
                "live_gdtf_replace_preview" => (true, false, false),
                "live_gdtf_revision" => (true, false, false),
                "live_gdtf_search" => (true, false, false),
                "live_gdtf_status" => (true, false, false),
                "live_selection_update" => (false, false, true),
                "live_selection_clear" => (false, true, true),
                "live_autopatch_apply" => (false, true, false),
                "live_fixture_mode" => (false, true, false),
                "live_patch_update" => (false, true, false),
                "live_batch_transform" | "live_position_transform" | "live_rotation_transform" => {
                    (false, true, false)
                }
                "live_build_asset" => (true, false, true),
                "live_build_assets" => (true, false, true),
                "live_build_assign" => (false, true, false),
                "live_build_context" => (true, false, true),
                "live_build_definition_create" => (false, false, false),
                "live_build_definition_rename" => (false, true, false),
                "live_build_fixtures_create" => (false, false, false),
                "live_build_fixtures_preview" => (true, false, false),
                "live_build_group_add" => (false, true, false),
                "live_build_group_create" => (false, false, false),
                "live_build_group_remove" => (false, true, false),
                "live_build_group_ungroup" => (false, true, false),
                "live_build_membership" => (true, false, true),
                "live_build_pipes_create" => (false, false, false),
                "live_build_pipes_resize" => (false, true, false),
                "live_build_properties" => (true, false, true),
                "live_build_rename" => (false, true, false),
                "live_build_run_create" => (false, false, false),
                "live_build_run_preview" => (true, false, false),
                "live_build_screens_create" => (false, false, false),
                "live_build_trusses_create" => (false, false, false),
                "live_build_trusses_preview" => (true, false, false),
                unexpected => panic!("unexpected MCP tool: {unexpected}"),
            };
            assert_eq!(
                tool.annotations.as_ref().unwrap().read_only_hint,
                Some(read_only)
            );
            assert_eq!(
                tool.annotations.as_ref().unwrap().destructive_hint,
                Some(destructive)
            );
            assert_eq!(
                tool.annotations.as_ref().unwrap().idempotent_hint,
                Some(idempotent)
            );
            assert_eq!(
                tool.annotations.as_ref().unwrap().open_world_hint,
                Some(matches!(
                    tool.name.as_ref(),
                    "live_gdtf_refresh" | "live_gdtf_download"
                ))
            );
            assert!(!tool.input_schema.contains_key("command"));
        }
        let position = PerastageMcp::tool_router()
            .list_all()
            .into_iter()
            .find(|tool| tool.name == "live_position_transform")
            .unwrap();
        let schema = serde_json::to_value(position.input_schema).unwrap();
        let required = schema["required"].as_array().unwrap();
        for field in ["axis", "millimeters", "relative", "space", "group"] {
            assert!(required.iter().any(|value| value == field));
        }
    }

    #[tokio::test]
    async fn typed_requests_map_to_exact_cli_argv_without_a_shell() {
        let (server, calls) = server(true);
        server
            .discover_capabilities(CancellationToken::new())
            .await
            .unwrap();
        server
            .live_scene_summary(
                CancellationToken::new(),
                Parameters(LiveArgs { port: Some(5001) }),
            )
            .await
            .unwrap();
        server
            .live_position_transform(
                CancellationToken::new(),
                Parameters(PositionArgs {
                    axis: Axis::Y,
                    millimeters: 1250.0,
                    relative: true,
                    space: TransformSpace::Local,
                    group: true,
                    port: None,
                }),
            )
            .await
            .unwrap();
        server
            .live_rotation_transform(
                CancellationToken::new(),
                Parameters(RotationArgs {
                    axis: Axis::Z,
                    degrees: -45.0,
                    relative: false,
                    space: TransformSpace::World,
                    group: false,
                    port: None,
                }),
            )
            .await
            .unwrap();
        assert_eq!(
            *calls.lock().unwrap(),
            [
                args(&["capabilities", "--json"]),
                args(&["live", "query", "scene.summary", "--port", "5001"]),
                args(&["live", "command", "pos y ++1.25 --local --group"]),
                args(&["live", "command", "rot z -45"]),
            ]
        );
    }

    #[tokio::test]
    async fn structured_cli_failures_are_preserved_as_tool_errors() {
        let (server, _) = server(false);
        let result = server
            .live_current_selection(
                CancellationToken::new(),
                Parameters(LiveArgs { port: None }),
            )
            .await
            .unwrap();
        assert_eq!(result.is_error, Some(true));
        let structured = result.structured_content.unwrap();
        assert_eq!(structured["exit_code"], 4);
        assert_eq!(structured["stderr"], "live unavailable");
        assert_eq!(structured["result"]["diagnostics"][0]["code"], "test");
    }

    #[tokio::test]
    async fn structured_cli_success_is_preserved_as_a_successful_tool_result() {
        let (server, _) = server(true);
        let result = server
            .live_selection_clear(
                CancellationToken::new(),
                Parameters(LiveArgs { port: None }),
            )
            .await
            .unwrap();
        assert_eq!(result.is_error, Some(false));
        let structured = result.structured_content.unwrap();
        assert_eq!(structured["success"], true);
        assert_eq!(structured["exit_code"], 0);
        assert_eq!(structured["result"]["ok"], true);
    }

    #[tokio::test]
    async fn inspection_tools_reject_mismatched_package_types_before_execution() {
        let (server, calls) = server(true);
        assert!(
            server
                .inspect(CancellationToken::new(), "scene.gdtf".into(), ".mvr")
                .await
                .is_err()
        );
        assert!(calls.lock().unwrap().is_empty());
        server
            .inspect(CancellationToken::new(), "SCENE.MVR".into(), ".mvr")
            .await
            .unwrap();
        assert_eq!(
            calls.lock().unwrap()[0],
            args(&["inspect", "SCENE.MVR", "--json"])
        );
    }
}

fn append_port(arguments: &mut Vec<OsString>, port: Option<u16>) {
    if let Some(port) = port {
        arguments.push("--port".into());
        arguments.push(port.to_string().into());
    }
}

#[derive(Serialize)]
struct SelectionRequest<'a> {
    target_kind: SelectionObjectKind,
    preserve_existing: bool,
    operation_kinds: Vec<SelectionOperationKind>,
    object_kinds: Vec<SelectionObjectKind>,
    object_uuids: Vec<&'a str>,
}

fn require_uuid(uuid: &str) -> Result<(), McpError> {
    if uuid.is_empty() {
        return Err(McpError::invalid_params(
            "Object UUID must not be empty.",
            None,
        ));
    }
    Ok(())
}

#[cfg(test)]
#[path = "server_live_tests.rs"]
mod live_tests;

#[cfg(test)]
#[path = "server_batch_tests.rs"]
mod batch_tests;

fn transform_command(
    keyword: &str,
    axis: &str,
    value: f64,
    relative: bool,
    space: TransformSpace,
    group: bool,
) -> Result<String, McpError> {
    if !value.is_finite() {
        return Err(McpError::invalid_params(
            "Transform value must be finite.",
            None,
        ));
    }
    let mut command = format!(
        "{keyword} {axis} {}{value}",
        if relative { "++" } else { "" }
    );
    if matches!(space, TransformSpace::Local) {
        command.push_str(" --local");
    }
    if group {
        command.push_str(" --group");
    }
    Ok(command)
}

#[tool_router(server_handler)]
impl PerastageMcp {
    #[tool(
        description = "Discover Perastage semantic capabilities and frontend exposure.",
        annotations(
            read_only_hint = true,
            destructive_hint = false,
            idempotent_hint = true,
            open_world_hint = false
        )
    )]
    async fn discover_capabilities(
        &self,
        cancel: CancellationToken,
    ) -> Result<CallToolResult, McpError> {
        self.run(cancel, args(&["capabilities", "--json"])).await
    }

    #[tool(
        description = "Inspect one MVR package and return its complete structured report.",
        annotations(
            read_only_hint = true,
            destructive_hint = false,
            idempotent_hint = true,
            open_world_hint = false
        )
    )]
    async fn inspect_mvr(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<InspectionArgs>,
    ) -> Result<CallToolResult, McpError> {
        self.inspect(cancel, input.path, ".mvr").await
    }

    #[tool(
        description = "Inspect one GDTF package and return its complete structured report.",
        annotations(
            read_only_hint = true,
            destructive_hint = false,
            idempotent_hint = true,
            open_world_hint = false
        )
    )]
    async fn inspect_gdtf(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<InspectionArgs>,
    ) -> Result<CallToolResult, McpError> {
        self.inspect(cancel, input.path, ".gdtf").await
    }

    #[tool(
        description = "Read the summary of the scene open in the local Perastage application.",
        annotations(
            read_only_hint = true,
            destructive_hint = false,
            idempotent_hint = true,
            open_world_hint = false
        )
    )]
    async fn live_scene_summary(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<LiveArgs>,
    ) -> Result<CallToolResult, McpError> {
        self.live(cancel, "query", "scene.summary", input.port)
            .await
    }

    #[tool(
        description = "Read the current selection from the local Perastage application.",
        annotations(
            read_only_hint = true,
            destructive_hint = false,
            idempotent_hint = true,
            open_world_hint = false
        )
    )]
    async fn live_current_selection(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<LiveArgs>,
    ) -> Result<CallToolResult, McpError> {
        self.live(cancel, "query", "scene.selection.get", input.port)
            .await
    }

    #[tool(
        description = "List deterministic object descriptors from the current local scene.",
        annotations(
            read_only_hint = true,
            destructive_hint = false,
            idempotent_hint = true,
            open_world_hint = false
        )
    )]
    async fn live_objects_list(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<LiveArgs>,
    ) -> Result<CallToolResult, McpError> {
        self.live(cancel, "query", "scene.objects.list", input.port)
            .await
    }

    #[tool(
        description = "Read one local scene object by explicit kind and stable UUID.",
        annotations(
            read_only_hint = true,
            destructive_hint = false,
            idempotent_hint = true,
            open_world_hint = false
        )
    )]
    async fn live_object_get(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<ObjectGetArgs>,
    ) -> Result<CallToolResult, McpError> {
        require_uuid(&input.uuid)?;
        #[derive(Serialize)]
        struct Lookup<'a> {
            kind: crate::arguments::ObjectKind,
            uuid: &'a str,
        }
        self.live_structured(
            cancel,
            "query",
            "scene.object.get",
            Lookup {
                kind: input.kind,
                uuid: &input.uuid,
            },
            input.port,
        )
        .await
    }

    #[tool(
        description = "List deterministic layer descriptors from the current local scene.",
        annotations(
            read_only_hint = true,
            destructive_hint = false,
            idempotent_hint = true,
            open_world_hint = false
        )
    )]
    async fn live_layers_list(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<LiveArgs>,
    ) -> Result<CallToolResult, McpError> {
        self.live(cancel, "query", "scene.layers.list", input.port)
            .await
    }

    #[tool(
        description = "List deterministic group descriptors from the current local scene.",
        annotations(
            read_only_hint = true,
            destructive_hint = false,
            idempotent_hint = true,
            open_world_hint = false
        )
    )]
    async fn live_groups_list(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<LiveArgs>,
    ) -> Result<CallToolResult, McpError> {
        self.live(cancel, "query", "scene.groups.list", input.port)
            .await
    }

    #[tool(
        description = "Replace, add to, or remove from one local selection category using ordered typed UUID references. Set preserve_existing to false to replace or clear the category. Every reference must match target_kind. Scene content, Undo, and dirty state are retained.",
        annotations(
            read_only_hint = false,
            destructive_hint = false,
            idempotent_hint = true,
            open_world_hint = false
        )
    )]
    async fn live_selection_update(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<SelectionUpdateArgs>,
    ) -> Result<CallToolResult, McpError> {
        let mut request = SelectionRequest {
            target_kind: input.target_kind,
            preserve_existing: input.preserve_existing,
            operation_kinds: Vec::new(),
            object_kinds: Vec::new(),
            object_uuids: Vec::new(),
        };
        for operation in &input.operations {
            for object in &operation.objects {
                require_uuid(&object.uuid)?;
                request.operation_kinds.push(operation.kind);
                request.object_kinds.push(object.kind);
                request.object_uuids.push(&object.uuid);
            }
        }
        self.live_structured(
            cancel,
            "execute",
            "scene.selection.update",
            request,
            input.port,
        )
        .await
    }

    #[tool(
        description = "Clear the supported current selection categories in the local Perastage application.",
        annotations(
            read_only_hint = false,
            destructive_hint = true,
            idempotent_hint = true,
            open_world_hint = false
        )
    )]
    async fn live_selection_clear(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<LiveArgs>,
    ) -> Result<CallToolResult, McpError> {
        self.live(cancel, "command", "clear", input.port).await
    }

    #[tool(
        description = "Apply one explicit position component to the current live selection.",
        annotations(
            read_only_hint = false,
            destructive_hint = true,
            idempotent_hint = false,
            open_world_hint = false
        )
    )]
    async fn live_position_transform(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<PositionArgs>,
    ) -> Result<CallToolResult, McpError> {
        let axis = input.axis.token();
        let command = transform_command(
            "pos",
            axis,
            input.millimeters / 1000.0,
            input.relative,
            input.space,
            input.group,
        )?;
        self.live(cancel, "command", &command, input.port).await
    }

    #[tool(
        description = "Request cancellation of the current catalog job.",
        annotations(
            read_only_hint = false,
            destructive_hint = false,
            idempotent_hint = false,
            open_world_hint = false
        )
    )]
    async fn live_gdtf_cancel(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<CatalogJob>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(cancel, "execute", "scene.gdtf.cancel", &input, input.port)
            .await
    }

    #[tool(
        description = "Download one explicit Share revision to the managed fixture library. Poll live_gdtf_job with the returned job_id.",
        annotations(
            read_only_hint = false,
            destructive_hint = false,
            idempotent_hint = false,
            open_world_hint = true
        )
    )]
    async fn live_gdtf_download(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<CatalogRid>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(cancel, "execute", "scene.gdtf.download", &input, input.port)
            .await
    }

    #[tool(
        description = "Read the latest catalog job status and result.",
        annotations(
            read_only_hint = true,
            destructive_hint = false,
            idempotent_hint = true,
            open_world_hint = false
        )
    )]
    async fn live_gdtf_job(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<CatalogJob>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(cancel, "query", "scene.gdtf.job", &input, input.port)
            .await
    }

    #[tool(
        description = "Rank a model or one active fixture UUID using the current matching policy. Poll live_gdtf_job with the returned job_id.",
        annotations(
            read_only_hint = true,
            destructive_hint = false,
            idempotent_hint = false,
            open_world_hint = false
        )
    )]
    async fn live_gdtf_rank(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<CatalogRank>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(cancel, "query", "scene.gdtf.rank", &input, input.port)
            .await
    }

    #[tool(
        description = "Refresh the shared catalog using saved GDTF Share credentials. Poll live_gdtf_job with the returned job_id.",
        annotations(
            read_only_hint = false,
            destructive_hint = false,
            idempotent_hint = false,
            open_world_hint = true
        )
    )]
    async fn live_gdtf_refresh(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<CatalogEmpty>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(cancel, "execute", "scene.gdtf.refresh", &input, input.port)
            .await
    }

    #[tool(
        description = "Apply an atomic profile replacement for explicit fixture UUIDs with the last downloaded RID and an exact mode. Preserves patch and selection.",
        annotations(
            read_only_hint = false,
            destructive_hint = false,
            idempotent_hint = false,
            open_world_hint = false
        )
    )]
    async fn live_gdtf_replace_apply(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<CatalogReplaceApply>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(
            cancel,
            "execute",
            "scene.gdtf.replace.apply",
            &input,
            input.port,
        )
        .await
    }

    #[tool(
        description = "Preview an atomic profile replacement for explicit fixture UUIDs with the last downloaded RID and an exact mode. Preserves patch and selection.",
        annotations(
            read_only_hint = true,
            destructive_hint = false,
            idempotent_hint = false,
            open_world_hint = false
        )
    )]
    async fn live_gdtf_replace_preview(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<CatalogReplacePreview>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(
            cancel,
            "query",
            "scene.gdtf.replace.preview",
            &input,
            input.port,
        )
        .await
    }

    #[tool(
        description = "Inspect one exact cached Share revision and its modes. Poll live_gdtf_job with the returned job_id.",
        annotations(
            read_only_hint = true,
            destructive_hint = false,
            idempotent_hint = false,
            open_world_hint = false
        )
    )]
    async fn live_gdtf_revision(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<CatalogRid>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(cancel, "query", "scene.gdtf.revision", &input, input.port)
            .await
    }

    #[tool(
        description = "Search cached catalog metadata offline. Poll live_gdtf_job with the returned job_id.",
        annotations(
            read_only_hint = true,
            destructive_hint = false,
            idempotent_hint = false,
            open_world_hint = false
        )
    )]
    async fn live_gdtf_search(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<CatalogSearch>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(cancel, "query", "scene.gdtf.search", &input, input.port)
            .await
    }

    #[tool(
        description = "Check the offline catalog generation and freshness. Poll live_gdtf_job with the returned job_id.",
        annotations(
            read_only_hint = true,
            destructive_hint = false,
            idempotent_hint = false,
            open_world_hint = false
        )
    )]
    async fn live_gdtf_status(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<CatalogEmpty>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(cancel, "query", "scene.gdtf.status", &input, input.port)
            .await
    }

    #[tool(
        description = "Apply a preview with identical options and token. Supply all preview UUIDs for global or the original ordered UUIDs for selection.",
        annotations(
            read_only_hint = false,
            destructive_hint = true,
            idempotent_hint = false,
            open_world_hint = false
        )
    )]
    async fn live_autopatch_apply(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<AutoApply>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(
            cancel,
            "execute",
            "scene.autopatch.apply",
            &input,
            input.port,
        )
        .await
    }

    #[tool(
        description = "Preview topology-based global patching or sequential patching in explicit UUID order after remaining fixtures. Does not change selection.",
        annotations(
            read_only_hint = true,
            destructive_hint = false,
            idempotent_hint = true,
            open_world_hint = false
        )
    )]
    async fn live_autopatch_preview(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<AutoPreview>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(
            cancel,
            "query",
            "scene.autopatch.preview",
            &input,
            input.port,
        )
        .await
    }

    #[tool(
        description = "Assign one exact GDTF mode per fixture UUID, retaining the existing addresses.",
        annotations(
            read_only_hint = false,
            destructive_hint = true,
            idempotent_hint = false,
            open_world_hint = false
        )
    )]
    async fn live_fixture_mode(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<ModeUpdate>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(cancel, "execute", "scene.fixture.mode", &input, input.port)
            .await
    }

    #[tool(
        description = "List modes and footprints by GDTF break for explicit fixtures.",
        annotations(
            read_only_hint = true,
            destructive_hint = false,
            idempotent_hint = true,
            open_world_hint = false
        )
    )]
    async fn live_fixture_modes(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<ModeQuery>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(cancel, "query", "scene.fixture.modes", &input, input.port)
            .await
    }

    #[tool(
        description = "Inspect one exact fixture or truss package and its validated modes or dimensions.",
        annotations(
            read_only_hint = true,
            destructive_hint = false,
            idempotent_hint = true,
            open_world_hint = false
        )
    )]
    async fn live_build_asset(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<BuildAsset>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(cancel, "query", "scene.build.asset", &input, input.port)
            .await
    }

    #[tool(
        description = "List local fixture or truss assets by name. Use asset for exact package details.",
        annotations(
            read_only_hint = true,
            destructive_hint = false,
            idempotent_hint = true,
            open_world_hint = false
        )
    )]
    async fn live_build_assets(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<BuildAssets>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(cancel, "query", "scene.build.assets", &input, input.port)
            .await
    }

    #[tool(
        description = "Set layer, class or position by UUID. Empty UUID clears class or position.",
        annotations(
            read_only_hint = false,
            destructive_hint = true,
            idempotent_hint = false,
            open_world_hint = false
        )
    )]
    async fn live_build_assign(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<BuildAssign>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(cancel, "execute", "scene.build.assign", &input, input.port)
            .await
    }

    #[tool(
        description = "Read the active scene revision before editing. Refresh after every change.",
        annotations(
            read_only_hint = true,
            destructive_hint = false,
            idempotent_hint = true,
            open_world_hint = false
        )
    )]
    async fn live_build_context(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<BuildContext>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(cancel, "query", "scene.build.context", &input, input.port)
            .await
    }

    #[tool(
        description = "Create a layer, class or position.",
        annotations(
            read_only_hint = false,
            destructive_hint = false,
            idempotent_hint = false,
            open_world_hint = false
        )
    )]
    async fn live_build_definition_create(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<BuildDefinitionCreate>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(
            cancel,
            "execute",
            "scene.build.definition.create",
            &input,
            input.port,
        )
        .await
    }

    #[tool(
        description = "Rename a layer, class or position by UUID.",
        annotations(
            read_only_hint = false,
            destructive_hint = true,
            idempotent_hint = false,
            open_world_hint = false
        )
    )]
    async fn live_build_definition_rename(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<BuildDefinitionRename>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(
            cancel,
            "execute",
            "scene.build.definition.rename",
            &input,
            input.port,
        )
        .await
    }

    #[tool(
        description = "Apply preview of unpatched fixtures with one exact asset and mode. Supply XYZ mm and roll, pitch, yaw degrees per name.",
        annotations(
            read_only_hint = false,
            destructive_hint = false,
            idempotent_hint = false,
            open_world_hint = false
        )
    )]
    async fn live_build_fixtures_create(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<BuildFixturesCreate>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(
            cancel,
            "execute",
            "scene.build.fixtures.create",
            &input,
            input.port,
        )
        .await
    }

    #[tool(
        description = "Preview unpatched fixtures with one exact asset and mode. Supply XYZ mm and roll, pitch, yaw degrees per name.",
        annotations(
            read_only_hint = true,
            destructive_hint = false,
            idempotent_hint = false,
            open_world_hint = false
        )
    )]
    async fn live_build_fixtures_preview(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<BuildFixturesPreview>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(
            cancel,
            "query",
            "scene.build.fixtures.preview",
            &input,
            input.port,
        )
        .await
    }

    #[tool(
        description = "Add explicit members to a group.",
        annotations(
            read_only_hint = false,
            destructive_hint = true,
            idempotent_hint = false,
            open_world_hint = false
        )
    )]
    async fn live_build_group_add(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<BuildGroupAdd>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(
            cancel,
            "execute",
            "scene.build.group.add",
            &input,
            input.port,
        )
        .await
    }

    #[tool(
        description = "Group explicit members in the same layer and parent.",
        annotations(
            read_only_hint = false,
            destructive_hint = false,
            idempotent_hint = false,
            open_world_hint = false
        )
    )]
    async fn live_build_group_create(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<BuildGroupCreate>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(
            cancel,
            "execute",
            "scene.build.group.create",
            &input,
            input.port,
        )
        .await
    }

    #[tool(
        description = "Remove explicit members from their group.",
        annotations(
            read_only_hint = false,
            destructive_hint = true,
            idempotent_hint = false,
            open_world_hint = false
        )
    )]
    async fn live_build_group_remove(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<BuildGroupRemove>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(
            cancel,
            "execute",
            "scene.build.group.remove",
            &input,
            input.port,
        )
        .await
    }

    #[tool(
        description = "Dissolve one exact group, keeping children.",
        annotations(
            read_only_hint = false,
            destructive_hint = true,
            idempotent_hint = false,
            open_world_hint = false
        )
    )]
    async fn live_build_group_ungroup(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<BuildGroupUngroup>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(
            cancel,
            "execute",
            "scene.build.group.ungroup",
            &input,
            input.port,
        )
        .await
    }

    #[tool(
        description = "List class or position definitions and member identities.",
        annotations(
            read_only_hint = true,
            destructive_hint = false,
            idempotent_hint = true,
            open_world_hint = false
        )
    )]
    async fn live_build_membership(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<BuildMembership>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(
            cancel,
            "query",
            "scene.build.membership",
            &input,
            input.port,
        )
        .await
    }

    #[tool(
        description = "Create native pipes from start poses. Supply XYZ mm and roll, pitch, yaw degrees per name.",
        annotations(
            read_only_hint = false,
            destructive_hint = false,
            idempotent_hint = false,
            open_world_hint = false
        )
    )]
    async fn live_build_pipes_create(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<BuildPipesCreate>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(
            cancel,
            "execute",
            "scene.build.pipes.create",
            &input,
            input.port,
        )
        .await
    }

    #[tool(
        description = "Resize native pipes at fixed starts. Omit wall for unknown thickness.",
        annotations(
            read_only_hint = false,
            destructive_hint = true,
            idempotent_hint = false,
            open_world_hint = false
        )
    )]
    async fn live_build_pipes_resize(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<BuildPipesResize>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(
            cancel,
            "execute",
            "scene.build.pipes.resize",
            &input,
            input.port,
        )
        .await
    }

    #[tool(
        description = "Inspect typed objects in request order. Kinds are fixture, truss, support, scene_object or group.",
        annotations(
            read_only_hint = true,
            destructive_hint = false,
            idempotent_hint = true,
            open_world_hint = false
        )
    )]
    async fn live_build_properties(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<BuildProperties>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(
            cancel,
            "query",
            "scene.build.properties",
            &input,
            input.port,
        )
        .await
    }

    #[tool(
        description = "Edit object names and optional fixture functions in UUID order.",
        annotations(
            read_only_hint = false,
            destructive_hint = true,
            idempotent_hint = false,
            open_world_hint = false
        )
    )]
    async fn live_build_rename(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<BuildRename>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(cancel, "execute", "scene.build.rename", &input, input.port)
            .await
    }

    #[tool(
        description = "Apply preview of one stock run from a single start pose and optional same-family stock assets. Supply XYZ mm and roll, pitch, yaw degrees per name.",
        annotations(
            read_only_hint = false,
            destructive_hint = false,
            idempotent_hint = false,
            open_world_hint = false
        )
    )]
    async fn live_build_run_create(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<BuildRunCreate>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(
            cancel,
            "execute",
            "scene.build.run.create",
            &input,
            input.port,
        )
        .await
    }

    #[tool(
        description = "Preview one stock run from a single start pose and optional same-family stock assets. Supply XYZ mm and roll, pitch, yaw degrees per name.",
        annotations(
            read_only_hint = true,
            destructive_hint = false,
            idempotent_hint = false,
            open_world_hint = false
        )
    )]
    async fn live_build_run_preview(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<BuildRunPreview>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(
            cancel,
            "query",
            "scene.build.run.preview",
            &input,
            input.port,
        )
        .await
    }

    #[tool(
        description = "Create video screens centered at XYZ mm and roll, pitch, yaw degrees per name.",
        annotations(
            read_only_hint = false,
            destructive_hint = false,
            idempotent_hint = false,
            open_world_hint = false
        )
    )]
    async fn live_build_screens_create(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<BuildScreensCreate>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(
            cancel,
            "execute",
            "scene.build.screens.create",
            &input,
            input.port,
        )
        .await
    }

    #[tool(
        description = "Apply preview of trusses from one exact definition. Supply XYZ mm and roll, pitch, yaw degrees per name.",
        annotations(
            read_only_hint = false,
            destructive_hint = false,
            idempotent_hint = false,
            open_world_hint = false
        )
    )]
    async fn live_build_trusses_create(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<BuildTrussesCreate>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(
            cancel,
            "execute",
            "scene.build.trusses.create",
            &input,
            input.port,
        )
        .await
    }

    #[tool(
        description = "Preview trusses from one exact definition. Supply XYZ mm and roll, pitch, yaw degrees per name.",
        annotations(
            read_only_hint = true,
            destructive_hint = false,
            idempotent_hint = false,
            open_world_hint = false
        )
    )]
    async fn live_build_trusses_preview(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<BuildTrussesPreview>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(
            cancel,
            "query",
            "scene.build.trusses.preview",
            &input,
            input.port,
        )
        .await
    }

    #[tool(
        description = "Read active DMX assignments and occupied ranges, optionally filtered by fixture UUIDs and universe.",
        annotations(
            read_only_hint = true,
            destructive_hint = false,
            idempotent_hint = true,
            open_world_hint = false
        )
    )]
    async fn live_patch_status(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<PatchFilter>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(cancel, "query", "scene.patch.status", &input, input.port)
            .await
    }

    #[tool(
        description = "Set primary DMX addresses in UUID order. An empty address clears the primary. Overlaps produce warnings.",
        annotations(
            read_only_hint = false,
            destructive_hint = true,
            idempotent_hint = false,
            open_world_hint = false
        )
    )]
    async fn live_patch_update(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<PatchUpdate>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(cancel, "execute", "scene.patch.update", &input, input.port)
            .await
    }

    #[tool(
        description = "Check DMX overlap, unresolved definitions, unpatched fixtures and invalid breaks.",
        annotations(
            read_only_hint = true,
            destructive_hint = false,
            idempotent_hint = true,
            open_world_hint = false
        )
    )]
    async fn live_patch_validate(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<PatchFilter>,
    ) -> Result<CallToolResult, McpError> {
        self.live_structured(cancel, "query", "scene.patch.validate", &input, input.port)
            .await
    }

    #[tool(
        description = "Apply ordered position (millimetres) and rotation (right-handed degrees) components to exact typed UUID targets as one atomic scene mutation. Repeated targets retain request order. Children are never promoted to a group; explicit groups synchronize their descendants. The current selection is preserved. Every target requires components with an explicit kind, axis, value, mode, and space. Local space affects relative operations. Invalid batches apply nothing; successful changes create one Undo entry, and semantic no-ops create none.",
        annotations(
            read_only_hint = false,
            destructive_hint = true,
            idempotent_hint = false,
            open_world_hint = false
        )
    )]
    async fn live_batch_transform(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<BatchTransformArgs>,
    ) -> Result<CallToolResult, McpError> {
        let request = crate::batch_transform::flatten(&input)?;
        self.live_structured(
            cancel,
            "execute",
            "scene.transform.batch",
            request,
            input.port,
        )
        .await
    }

    #[tool(
        description = "Apply one right-handed rotation component in degrees to the current live selection (X Roll, Y Pitch, Z Yaw).",
        annotations(
            read_only_hint = false,
            destructive_hint = true,
            idempotent_hint = false,
            open_world_hint = false
        )
    )]
    async fn live_rotation_transform(
        &self,
        cancel: CancellationToken,
        Parameters(input): Parameters<RotationArgs>,
    ) -> Result<CallToolResult, McpError> {
        let axis = input.axis.token();
        let command = transform_command(
            "rot",
            axis,
            input.degrees,
            input.relative,
            input.space,
            input.group,
        )?;
        self.live(cancel, "command", &command, input.port).await
    }
}
