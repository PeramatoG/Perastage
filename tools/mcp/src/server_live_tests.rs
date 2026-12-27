use super::tests::server;
use super::*;
use crate::arguments::{ObjectKind, SelectionObjectReference, SelectionOperation};
use serde_json::{Value, json};

#[tokio::test]
async fn discovery_queries_map_to_exact_cli_argv() {
    let (server, calls) = server(true);
    server
        .live_objects_list(
            CancellationToken::new(),
            Parameters(LiveArgs { port: None }),
        )
        .await
        .unwrap();
    server
        .live_layers_list(
            CancellationToken::new(),
            Parameters(LiveArgs { port: Some(5002) }),
        )
        .await
        .unwrap();
    server
        .live_groups_list(
            CancellationToken::new(),
            Parameters(LiveArgs { port: None }),
        )
        .await
        .unwrap();
    server
        .live_current_selection(
            CancellationToken::new(),
            Parameters(LiveArgs { port: Some(5003) }),
        )
        .await
        .unwrap();
    assert_eq!(
        *calls.lock().unwrap(),
        [
            args(&["live", "query", "scene.objects.list"]),
            args(&["live", "query", "scene.layers.list", "--port", "5002"]),
            args(&["live", "query", "scene.groups.list"]),
            args(&["live", "query", "scene.selection.get", "--port", "5003"]),
        ]
    );
}

#[tokio::test]
async fn object_lookup_maps_all_kinds_and_uuids_to_exact_structured_cli_argv() {
    let (server, calls) = server(true);
    for (kind, token) in [
        (ObjectKind::Fixture, "fixture"),
        (ObjectKind::Truss, "truss"),
        (ObjectKind::Support, "support"),
        (ObjectKind::SceneObject, "scene_object"),
        (ObjectKind::Group, "group"),
    ] {
        server
            .live_object_get(
                CancellationToken::new(),
                Parameters(ObjectGetArgs {
                    kind,
                    uuid: "object-uuid".into(),
                    port: Some(5004),
                }),
            )
            .await
            .unwrap();
        assert_eq!(
            calls.lock().unwrap().last().unwrap(),
            &args(&[
                "live",
                "query",
                "scene.object.get",
                "--args",
                &format!(r#"{{"kind":"{token}","uuid":"object-uuid"}}"#),
                "--port",
                "5004",
            ])
        );
    }
    server
        .live_object_get(
            CancellationToken::new(),
            Parameters(ObjectGetArgs {
                kind: ObjectKind::Fixture,
                uuid: "quote\"\\\n$(object)".into(),
                port: None,
            }),
        )
        .await
        .unwrap();
    assert_eq!(
        calls.lock().unwrap().last().unwrap(),
        &args(&[
            "live",
            "query",
            "scene.object.get",
            "--args",
            r#"{"kind":"fixture","uuid":"quote\"\\\n$(object)"}"#,
        ])
    );
}

#[tokio::test]
async fn selection_replace_add_and_remove_map_all_categories_to_exact_cli_requests() {
    let (server, calls) = server(true);
    for kind in ["fixture", "truss", "support", "scene_object"] {
        for (preserve_existing, operation) in [(false, "add"), (true, "add"), (true, "remove")] {
            let input: SelectionUpdateArgs = serde_json::from_value(json!({
                "target_kind": kind,
                "preserve_existing": preserve_existing,
                "operations": [{"kind": operation, "objects": [{"kind": kind, "uuid": "object-uuid"}]}],
                "port": 5005
            }))
            .unwrap();
            server
                .live_selection_update(CancellationToken::new(), Parameters(input))
                .await
                .unwrap();
            let serialized = format!(
                r#"{{"target_kind":"{kind}","preserve_existing":{preserve_existing},"operation_kinds":["{operation}"],"object_kinds":["{kind}"],"object_uuids":["object-uuid"]}}"#
            );
            assert_eq!(
                calls.lock().unwrap().last().unwrap(),
                &args(&[
                    "live",
                    "execute",
                    "scene.selection.update",
                    "--args",
                    &serialized,
                    "--port",
                    "5005",
                ])
            );
        }
    }
    assert_eq!(calls.lock().unwrap().len(), 12);
}

#[tokio::test]
async fn selection_mapping_preserves_operation_order_and_empty_category_updates() {
    let (server, calls) = server(true);
    let input = serde_json::from_value(json!({
        "target_kind": "support",
        "preserve_existing": false,
        "operations": [
            {"kind": "add", "objects": [{"kind": "support", "uuid": "a"}, {"kind": "support", "uuid": "b"}]},
            {"kind": "remove", "objects": [{"kind": "support", "uuid": "a"}]},
            {"kind": "add", "objects": []},
            {"kind": "add", "objects": [{"kind": "support", "uuid": "a"}]}
        ]
    }))
    .unwrap();
    server
        .live_selection_update(CancellationToken::new(), Parameters(input))
        .await
        .unwrap();
    server
        .live_selection_update(
            CancellationToken::new(),
            Parameters(SelectionUpdateArgs {
                target_kind: SelectionObjectKind::SceneObject,
                preserve_existing: false,
                operations: Vec::new(),
                port: None,
            }),
        )
        .await
        .unwrap();
    assert_eq!(
        *calls.lock().unwrap(),
        [
            args(&[
                "live",
                "execute",
                "scene.selection.update",
                "--args",
                r#"{"target_kind":"support","preserve_existing":false,"operation_kinds":["add","add","remove","add"],"object_kinds":["support","support","support","support"],"object_uuids":["a","b","a","a"]}"#,
            ]),
            args(&[
                "live",
                "execute",
                "scene.selection.update",
                "--args",
                r#"{"target_kind":"scene_object","preserve_existing":false,"operation_kinds":[],"object_kinds":[],"object_uuids":[]}"#,
            ]),
        ]
    );
}

fn schema(name: &str) -> Value {
    let tool = PerastageMcp::tool_router()
        .list_all()
        .into_iter()
        .find(|tool| tool.name == name)
        .unwrap();
    serde_json::to_value(tool.input_schema).unwrap()
}

#[test]
fn discovery_and_selection_schemas_require_explicit_typed_inputs() {
    for name in ["live_objects_list", "live_layers_list", "live_groups_list"] {
        let schema = schema(name);
        assert_eq!(schema["additionalProperties"], false);
        let properties = schema["properties"].as_object().unwrap();
        assert_eq!(properties.len(), 1);
        assert!(properties.contains_key("port"));
    }
    let lookup = schema("live_object_get");
    assert_eq!(lookup["required"], json!(["kind", "uuid"]));
    assert_eq!(lookup["properties"]["uuid"]["minLength"], 1);
    assert_eq!(
        lookup["$defs"]["ObjectKind"]["enum"],
        json!(["fixture", "truss", "support", "scene_object", "group"])
    );
    let update = schema("live_selection_update");
    assert_eq!(
        update["required"],
        json!(["target_kind", "preserve_existing", "operations"])
    );
    assert_eq!(update["additionalProperties"], false);
    let definitions = &update["$defs"];
    assert_eq!(
        definitions["SelectionObjectKind"]["enum"],
        json!(["fixture", "truss", "support", "scene_object"])
    );
    assert_eq!(
        definitions["SelectionOperationKind"]["enum"],
        json!(["add", "remove"])
    );
    assert_eq!(
        definitions["SelectionOperation"]["required"],
        json!(["kind", "objects"])
    );
    assert_eq!(
        definitions["SelectionOperation"]["additionalProperties"],
        false
    );
    assert_eq!(
        definitions["SelectionObjectReference"]["required"],
        json!(["kind", "uuid"])
    );
    assert_eq!(
        definitions["SelectionObjectReference"]["properties"]["uuid"]["minLength"],
        1
    );
    assert_eq!(
        definitions["SelectionObjectReference"]["additionalProperties"],
        false
    );
}

#[tokio::test]
async fn malformed_selection_inputs_and_empty_uuids_never_invoke_the_cli() {
    let (server, calls) = server(true);
    for value in [
        json!({"target_kind": "group", "preserve_existing": false, "operations": []}),
        json!({"target_kind": "fixture", "preserve_existing": false}),
        json!({"target_kind": "fixture", "preserve_existing": false, "operations": [{"kind": "toggle", "objects": []}]}),
        json!({"target_kind": "fixture", "preserve_existing": false, "operations": [{"kind": "add", "objects": [{"kind": "fixture"}]}]}),
        json!({"target_kind": "fixture", "preserve_existing": false, "operations": [], "command": "clear"}),
        json!({"target_kind": "fixture", "preserve_existing": false, "operations": [{"kind": "add", "objects": [{"kind": "fixture", "uuid": "a", "name": "Fixture"}]}]}),
    ] {
        assert!(serde_json::from_value::<SelectionUpdateArgs>(value).is_err());
    }
    assert!(serde_json::from_value::<ObjectGetArgs>(json!({"kind": "fixture"})).is_err());
    assert!(
        serde_json::from_value::<ObjectGetArgs>(json!({"kind": "layer", "uuid": "a"})).is_err()
    );
    assert!(serde_json::from_value::<LiveArgs>(json!({"filter": "blinder"})).is_err());
    assert!(
        server
            .live_object_get(
                CancellationToken::new(),
                Parameters(ObjectGetArgs {
                    kind: ObjectKind::Fixture,
                    uuid: String::new(),
                    port: None,
                })
            )
            .await
            .is_err()
    );
    assert!(
        server
            .live_selection_update(
                CancellationToken::new(),
                Parameters(SelectionUpdateArgs {
                    target_kind: SelectionObjectKind::Fixture,
                    preserve_existing: false,
                    operations: vec![SelectionOperation {
                        kind: SelectionOperationKind::Add,
                        objects: vec![
                            SelectionObjectReference {
                                kind: SelectionObjectKind::Fixture,
                                uuid: "valid".into()
                            },
                            SelectionObjectReference {
                                kind: SelectionObjectKind::Fixture,
                                uuid: String::new()
                            },
                        ],
                    }],
                    port: None,
                })
            )
            .await
            .is_err()
    );
    assert!(calls.lock().unwrap().is_empty());
}

#[tokio::test]
async fn missing_objects_and_kind_mismatches_are_validated_by_the_cli() {
    let (server, calls) = server(false);
    let input = serde_json::from_value(json!({
        "target_kind": "fixture",
        "preserve_existing": false,
        "operations": [{"kind": "add", "objects": [{"kind": "truss", "uuid": "missing"}]}]
    }))
    .unwrap();
    let result = server
        .live_selection_update(CancellationToken::new(), Parameters(input))
        .await
        .unwrap();
    assert_eq!(result.is_error, Some(true));
    assert_eq!(
        result.structured_content.unwrap()["result"]["diagnostics"][0]["code"],
        "test"
    );
    assert_eq!(
        *calls.lock().unwrap(),
        [args(&[
            "live",
            "execute",
            "scene.selection.update",
            "--args",
            r#"{"target_kind":"fixture","preserve_existing":false,"operation_kinds":["add"],"object_kinds":["truss"],"object_uuids":["missing"]}"#,
        ])]
    );
}

#[test]
fn dmx_tools_require_explicit_mutation_targets_and_reject_extra_fields() {
    let tools = PerastageMcp::tool_router().list_all();
    for (name, required) in [
        ("live_patch_status", json!([])),
        ("live_patch_validate", json!([])),
        ("live_fixture_modes", json!(["fixture_uuids"])),
        ("live_patch_update", json!(["fixture_uuids", "addresses"])),
        ("live_fixture_mode", json!(["fixture_uuids", "modes"])),
        ("live_autopatch_preview", json!(["scope"])),
        (
            "live_autopatch_apply",
            json!(["fixture_uuids", "scope", "preview_token"]),
        ),
    ] {
        let tool = tools.iter().find(|t| t.name == name).unwrap();
        let schema = serde_json::to_value(&tool.input_schema).unwrap();
        assert_eq!(schema["additionalProperties"], false);
        assert_eq!(
            schema.get("required").cloned().unwrap_or(json!([])),
            required
        );
        assert!(schema["properties"].get("port").is_some());
    }
    assert!(serde_json::from_value::<PatchFilter>(json!({"path":"x"})).is_err());
    assert!(serde_json::from_value::<AutoApply>(json!({"scope":"global"})).is_err());
}

#[tokio::test]
async fn dmx_and_catalog_requests_use_only_typed_live_arguments() {
    let (server, calls) = server(true);
    macro_rules! check {
        ($tool:ident, $op:literal, $id:literal, $args:expr) => {{
            let mut input = $args;
            input["port"] = json!(5020);
            server
                .$tool(
                    CancellationToken::new(),
                    Parameters(serde_json::from_value(input).unwrap()),
                )
                .await
                .unwrap();
            let argv = calls.lock().unwrap().pop().unwrap();
            assert_eq!(argv[..4], args(&["live", $op, $id, "--args"]));
            assert_eq!(
                serde_json::from_str::<Value>(argv[4].to_str().unwrap()).unwrap(),
                $args
            );
            assert_eq!(argv[5..], args(&["--port", "5020"]));
        }};
    }
    check!(
        live_build_asset,
        "query",
        "scene.build.asset",
        json!({"kind":"id","asset_id":"id"})
    );
    check!(
        live_build_assets,
        "query",
        "scene.build.assets",
        json!({"kind":"id","search":"id","offset":1,"limit":1})
    );
    check!(
        live_build_assign,
        "execute",
        "scene.build.assign",
        json!({"context":"id","kind":"id","uuid":"id","kinds":["a"],"uuids":["a"]})
    );
    check!(
        live_build_context,
        "query",
        "scene.build.context",
        json!({})
    );
    check!(
        live_build_definition_create,
        "execute",
        "scene.build.definition.create",
        json!({"context":"id","kind":"id","name":"id"})
    );
    check!(
        live_build_definition_rename,
        "execute",
        "scene.build.definition.rename",
        json!({"context":"id","kind":"id","uuid":"id","name":"id"})
    );
    check!(
        live_build_fixtures_create,
        "execute",
        "scene.build.fixtures.create",
        json!({"context":"id","names":["a"],"poses":[0.0],"layer_uuid":"id","class_uuid":"id","position_uuid":"id","asset_id":"id","mode":"id","fixture_ids":[1],"preview_token":"id"})
    );
    check!(
        live_build_fixtures_preview,
        "query",
        "scene.build.fixtures.preview",
        json!({"context":"id","names":["a"],"poses":[0.0],"layer_uuid":"id","class_uuid":"id","position_uuid":"id","asset_id":"id","mode":"id","fixture_ids":[1]})
    );
    check!(
        live_build_group_add,
        "execute",
        "scene.build.group.add",
        json!({"context":"id","group_uuid":"id","kinds":["a"],"uuids":["a"]})
    );
    check!(
        live_build_group_create,
        "execute",
        "scene.build.group.create",
        json!({"context":"id","name":"id","kinds":["a"],"uuids":["a"]})
    );
    check!(
        live_build_group_remove,
        "execute",
        "scene.build.group.remove",
        json!({"context":"id","group_uuid":"id","kinds":["a"],"uuids":["a"]})
    );
    check!(
        live_build_group_ungroup,
        "execute",
        "scene.build.group.ungroup",
        json!({"context":"id","group_uuid":"id"})
    );
    check!(
        live_build_membership,
        "query",
        "scene.build.membership",
        json!({"kind":"id","offset":1,"limit":1,"member_offset":1})
    );
    check!(
        live_build_pipes_create,
        "execute",
        "scene.build.pipes.create",
        json!({"context":"id","names":["a"],"poses":[0.0],"layer_uuid":"id","class_uuid":"id","position_uuid":"id","length_mm":1.0,"diameter_mm":1.0,"wall_mm":1.0})
    );
    check!(
        live_build_pipes_resize,
        "execute",
        "scene.build.pipes.resize",
        json!({"context":"id","uuids":["a"],"length_mm":1.0,"diameter_mm":1.0,"wall_mm":1.0})
    );
    check!(
        live_build_properties,
        "query",
        "scene.build.properties",
        json!({"kinds":["a"],"uuids":["a"]})
    );
    check!(
        live_build_rename,
        "execute",
        "scene.build.rename",
        json!({"context":"id","kinds":["a"],"uuids":["a"],"names":["a"],"functions":["a"]})
    );
    check!(
        live_build_run_create,
        "execute",
        "scene.build.run.create",
        json!({"context":"id","names":["a"],"poses":[0.0],"layer_uuid":"id","class_uuid":"id","position_uuid":"id","length_mm":1.0,"asset_ids":["a"],"preview_token":"id","accept_generic":true})
    );
    check!(
        live_build_run_preview,
        "query",
        "scene.build.run.preview",
        json!({"context":"id","names":["a"],"poses":[0.0],"layer_uuid":"id","class_uuid":"id","position_uuid":"id","length_mm":1.0,"asset_ids":["a"]})
    );
    check!(
        live_build_screens_create,
        "execute",
        "scene.build.screens.create",
        json!({"context":"id","names":["a"],"poses":[0.0],"layer_uuid":"id","class_uuid":"id","width_mm":1.0,"height_mm":1.0,"depth_mm":1.0})
    );
    check!(
        live_build_trusses_create,
        "execute",
        "scene.build.trusses.create",
        json!({"context":"id","names":["a"],"poses":[0.0],"layer_uuid":"id","class_uuid":"id","position_uuid":"id","asset_id":"id","preview_token":"id"})
    );
    check!(
        live_build_trusses_preview,
        "query",
        "scene.build.trusses.preview",
        json!({"context":"id","names":["a"],"poses":[0.0],"layer_uuid":"id","class_uuid":"id","position_uuid":"id","asset_id":"id"})
    );
    check!(live_gdtf_status, "query", "scene.gdtf.status", json!({}));
    check!(
        live_gdtf_search,
        "query",
        "scene.gdtf.search",
        json!({"model":"Aura","offset":4,"limit":5})
    );
    check!(
        live_gdtf_rank,
        "query",
        "scene.gdtf.rank",
        json!({"model":"Spot","manufacturer":"Example","mode":"Wide","footprint":20})
    );
    check!(
        live_gdtf_rank,
        "query",
        "scene.gdtf.rank",
        json!({"fixture_uuid":"a"})
    );
    check!(
        live_gdtf_replace_apply,
        "execute",
        "scene.gdtf.replace.apply",
        json!({"fixture_uuids":["a","b"],"rid":"100","mode":"Basic","preview_token":"abc"})
    );
    check!(
        live_gdtf_replace_preview,
        "query",
        "scene.gdtf.replace.preview",
        json!({"fixture_uuids":["a","b"],"rid":"100","mode":"Basic"})
    );
    check!(
        live_gdtf_revision,
        "query",
        "scene.gdtf.revision",
        json!({"rid":"100"})
    );
    check!(
        live_gdtf_refresh,
        "execute",
        "scene.gdtf.refresh",
        json!({})
    );
    check!(
        live_gdtf_download,
        "execute",
        "scene.gdtf.download",
        json!({"rid":"100"})
    );
    check!(
        live_gdtf_job,
        "query",
        "scene.gdtf.job",
        json!({"job_id":"3"})
    );
    check!(
        live_gdtf_cancel,
        "execute",
        "scene.gdtf.cancel",
        json!({"job_id":"3"})
    );
    check!(
        live_patch_status,
        "query",
        "scene.patch.status",
        json!({"universe":2})
    );
    check!(
        live_patch_validate,
        "query",
        "scene.patch.validate",
        json!({})
    );
    check!(
        live_fixture_modes,
        "query",
        "scene.fixture.modes",
        json!({"fixture_uuids":["a"]})
    );
    check!(
        live_patch_update,
        "execute",
        "scene.patch.update",
        json!({"fixture_uuids":["b","a"],"addresses":["","2.11"]})
    );
    check!(
        live_fixture_mode,
        "execute",
        "scene.fixture.mode",
        json!({"fixture_uuids":["b"],"modes":["Basic"]})
    );
    check!(
        live_autopatch_preview,
        "query",
        "scene.autopatch.preview",
        json!({"scope":"global","start_channel":2})
    );
    check!(
        live_autopatch_apply,
        "execute",
        "scene.autopatch.apply",
        json!({"scope":"selection","fixture_uuids":["b","a"],"preview_token":"plan"})
    );
}

#[test]
fn catalog_schemas_only_expose_typed_inputs() {
    let tools = PerastageMcp::tool_router().list_all();
    for (name, keys) in [
        ("live_gdtf_status", vec!["port"]),
        ("live_gdtf_refresh", vec!["port"]),
        ("live_gdtf_job", vec!["port", "job_id"]),
        ("live_gdtf_cancel", vec!["port", "job_id"]),
        ("live_gdtf_download", vec!["port", "rid"]),
        (
            "live_gdtf_replace_apply",
            vec!["port", "fixture_uuids", "rid", "mode", "preview_token"],
        ),
        (
            "live_gdtf_replace_preview",
            vec!["port", "fixture_uuids", "rid", "mode"],
        ),
        ("live_gdtf_revision", vec!["port", "rid"]),
        (
            "live_gdtf_search",
            vec![
                "port",
                "general",
                "manufacturer",
                "model",
                "limit",
                "offset",
            ],
        ),
        (
            "live_gdtf_rank",
            vec![
                "port",
                "fixture_uuid",
                "model",
                "manufacturer",
                "mode",
                "footprint",
                "limit",
            ],
        ),
    ] {
        let tool = tools.iter().find(|t| t.name == name).unwrap();
        let schema = serde_json::to_value(&tool.input_schema).unwrap();
        assert_eq!(schema["additionalProperties"], false);
        let properties = schema["properties"].as_object().unwrap();
        assert_eq!(properties.len(), keys.len());
        assert!(keys.iter().all(|key| properties.contains_key(*key)));
    }
    assert!(serde_json::from_value::<CatalogRid>(json!({"rid":"2","path":"x"})).is_err());
    assert!(serde_json::from_value::<CatalogEmpty>(json!({"password":"x"})).is_err());
}
