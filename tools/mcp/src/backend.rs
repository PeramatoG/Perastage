use serde::Serialize;
use serde_json::{Value, json};
use std::ffi::{OsStr, OsString};
use std::process::Stdio;
use std::time::Duration;
use tokio::{
    io::{AsyncRead, AsyncReadExt},
    process::Command,
    sync::Semaphore,
};
use tokio_util::sync::CancellationToken;

pub type ResponseFuture<'a> = std::pin::Pin<Box<dyn Future<Output = CliResponse> + Send + 'a>>;
static SLOTS: Semaphore = Semaphore::const_new(4);

#[derive(Clone, Debug, Serialize)]
pub struct CliResponse {
    pub success: bool,
    pub exit_code: Option<i32>,
    pub result: Value,
    pub stderr: String,
}

pub trait CliBackend: Send + Sync + 'static {
    fn invoke<'a>(
        &'a self,
        arguments: &'a [OsString],
        cancel: CancellationToken,
    ) -> ResponseFuture<'a>;
}

#[derive(Clone, Debug)]
pub struct ProcessCliBackend {
    executable: OsString,
}

impl ProcessCliBackend {
    pub fn new(executable: impl Into<OsString>) -> Self {
        Self {
            executable: executable.into(),
        }
    }

    async fn execute(
        &self,
        arguments: &[OsString],
        cancel: CancellationToken,
        timeout: Duration,
    ) -> CliResponse {
        let Ok(_slot) = SLOTS.try_acquire() else {
            return failure("CLI concurrency limit reached.", false);
        };
        if cancel.is_cancelled() {
            return failure("Canceled before CLI launch.", false);
        }
        let mutation = arguments.first().is_some_and(|s| s == "live")
            && arguments
                .get(1)
                .is_some_and(|s| s == "execute" || s == "command");
        let mut command = Command::new(&self.executable);
        command.args(arguments);
        if arguments.first().is_some_and(|s| s == "live") {
            command.args(["--wire-version", "2"]);
        } else {
            command.env_remove("PERASTAGE_LIVE_AUTH_FILE");
        }
        let mut child = match command
            .stdin(Stdio::null())
            .stdout(Stdio::piped())
            .stderr(Stdio::piped())
            .kill_on_drop(true)
            .spawn()
        {
            Ok(child) => child,
            Err(error) => {
                return CliResponse {
                    success: false,
                    exit_code: None,
                    result: json!({"adapter_diagnostic":"Perastage CLI is unavailable.","kind":error.kind().to_string()}),
                    stderr: error.to_string(),
                };
            }
        };
        let op = arguments
            .first()
            .map(|s| s.to_string_lossy().into_owned())
            .unwrap_or_default();
        Self::supervise(&mut child, op, mutation, cancel, timeout).await
    }

    async fn supervise(
        child: &mut tokio::process::Child,
        op: String,
        mutation: bool,
        cancel: CancellationToken,
        timeout: Duration,
    ) -> CliResponse {
        let out = child.stdout.take().unwrap();
        let err = child.stderr.take().unwrap();
        let mut stdout = Vec::new();
        let mut stderr = Vec::new();
        let result = tokio::select! {
            _ = cancel.cancelled() => Err("CLI request canceled.".to_owned()),
            _ = tokio::time::sleep(timeout) => Err("CLI deadline exceeded.".to_owned()),
            result = async {
                tokio::try_join!(
                    child.wait(),
                    drain(out, &mut stdout, 64 * 1024 * 1024),
                    drain(err, &mut stderr, 1024 * 1024)
                )
            } => result.map_err(|e| e.to_string())
        };
        let stderr = String::from_utf8_lossy(&stderr).trim_end().to_owned();
        let code = match result {
            Ok((status, _, _)) => status.code(),
            Err(reason) => {
                let _ = child.start_kill();
                let _ = child.wait().await;
                let mut response = failure(&reason, mutation);
                response.stderr = stderr;
                return response;
            }
        };
        tokio::task::spawn_blocking(move || response(&op, code, stdout, stderr, mutation))
            .await
            .unwrap_or_else(|_| failure("CLI response processing failed.", mutation))
    }
}

async fn drain(
    pipe: impl AsyncRead + Unpin,
    bytes: &mut Vec<u8>,
    limit: u64,
) -> std::io::Result<()> {
    pipe.take(limit + 1).read_to_end(bytes).await?;
    if bytes.len() as u64 > limit {
        return Err(std::io::Error::other("CLI output limit exceeded."));
    }
    Ok(())
}

fn failure(reason: &str, mutation: bool) -> CliResponse {
    let diagnostic = if mutation {
        format!("{reason} Live mutation outcome unknown. Check the scene before retrying.")
    } else {
        reason.to_owned()
    };
    CliResponse {
        success: false,
        exit_code: None,
        result: json!({"adapter_diagnostic":diagnostic}),
        stderr: String::new(),
    }
}

fn response(
    op: &str,
    code: Option<i32>,
    stdout: Vec<u8>,
    stderr: String,
    mutation: bool,
) -> CliResponse {
    let parsed = serde_json::from_slice::<Value>(&stdout)
        .ok()
        .filter(Value::is_object);
    if let Some(result) = parsed {
        let valid = match op {
            "capabilities" => result["schema_version"] == 1 && result["operations"].is_array(),
            "inspect" => result["success"].is_boolean() && result["has_findings"].is_boolean(),
            "live" => {
                result["schema_version"] == 1
                    && result["ok"] == true
                    && (result["result"].is_object() || result["result"].is_array())
                    && (!mutation || result["result"]["success"] == true)
            }
            _ => false,
        };
        if code != Some(0) || valid {
            return CliResponse {
                success: code == Some(0) && result["success"] != false,
                exit_code: code,
                result,
                stderr,
            };
        }
    }
    let mut error = failure(
        "Perastage CLI did not return the required structured JSON.",
        mutation,
    );
    error.exit_code = code;
    error.stderr = stderr;
    error.result["raw_stdout"] = String::from_utf8_lossy(&stdout[..stdout.len().min(4096)])
        .into_owned()
        .into();
    error
}

impl CliBackend for ProcessCliBackend {
    fn invoke<'a>(
        &'a self,
        arguments: &'a [OsString],
        cancel: CancellationToken,
    ) -> ResponseFuture<'a> {
        let seconds = if arguments.first().is_some_and(|arg| arg == "inspect") {
            600
        } else {
            30
        };
        Box::pin(self.execute(arguments, cancel, Duration::from_secs(seconds)))
    }
}

pub fn args(values: &[&str]) -> Vec<OsString> {
    values.iter().map(OsStr::new).map(OsString::from).collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[tokio::test]
    async fn unavailable_cli_returns_a_structured_adapter_diagnostic() {
        let backend = ProcessCliBackend::new("definitely-not-a-perastage-executable");
        let response = backend
            .invoke(&args(&["capabilities", "--json"]), CancellationToken::new())
            .await;
        assert!(!response.success);
        assert_eq!(response.exit_code, None);
        assert_eq!(
            response.result["adapter_diagnostic"],
            "Perastage CLI is unavailable."
        );
        assert!(!response.stderr.is_empty());
    }
    #[test]
    fn checks_envelopes_and_preserves_structured_findings() {
        let reply = |op, code, body: &str| {
            response(
                op,
                Some(code),
                body.as_bytes().to_vec(),
                "detail".into(),
                false,
            )
        };
        for bad in ["", "not json", "null", "[]", "{}", r#"{"ok":true}"#] {
            assert!(!reply("live", 0, bad).success);
        }
        for op in ["inspect", "capabilities"] {
            assert!(!reply(op, 0, "{}").success);
        }
        let findings = r#"{"success":true,"has_findings":true,"diagnostics":[{"code":"x"}]}"#;
        assert!(reply("inspect", 0, findings).success);
        let error = reply("inspect", 3, findings);
        assert!(!error.success);
        assert_eq!(error.exit_code, Some(3));
        assert_eq!(error.result["diagnostics"][0]["code"], "x");
        assert_eq!(error.stderr, "detail");
        assert!(reply("capabilities", 0, r#"{"schema_version":1,"operations":[]}"#).success);
        assert!(reply("live", 0, r#"{"schema_version":1,"ok":true,"result":{}}"#).success);
    }

    #[tokio::test]
    async fn malformed_exit_zero_is_a_tool_failure() {
        let backend = ProcessCliBackend::new(std::env::current_exe().unwrap());
        let reply = backend
            .invoke(&args(&["--list"]), CancellationToken::new())
            .await;
        assert_eq!(reply.exit_code, Some(0));
        assert!(!reply.success);
        assert!(reply.result["adapter_diagnostic"].is_string());
    }

    // Reuse the test executable as a controlled child, including on Windows.
    #[tokio::test]
    async fn bounded_child_lifetime() {
        const KEY: &str = "PERASTAGE_TEST_PIPE_BEHAVIOR";
        if let Ok(mode) = std::env::var(KEY) {
            if mode == "overflow" {
                use std::io::Write;
                let _ = std::io::stderr().write_all(&vec![b'x'; 1024 * 1024 + 1]);
            }
            std::thread::park();
            return;
        }
        for mode in ["cancel", "timeout", "overflow"] {
            let mut child = Command::new(std::env::current_exe().unwrap())
                .args([
                    "--exact",
                    "backend::tests::bounded_child_lifetime",
                    "--nocapture",
                ])
                .env(KEY, mode)
                .stdout(Stdio::piped())
                .stderr(Stdio::piped())
                .kill_on_drop(true)
                .spawn()
                .unwrap();
            let cancel = CancellationToken::new();
            if mode == "cancel" {
                cancel.cancel();
            }
            let deadline = if mode == "timeout" {
                Duration::from_millis(100)
            } else {
                Duration::from_secs(10)
            };
            let result =
                ProcessCliBackend::supervise(&mut child, "live".into(), true, cancel, deadline)
                    .await;
            assert!(child.id().is_none());
            assert!(!result.success);
            let detail = result.result["adapter_diagnostic"].as_str().unwrap();
            assert!(detail.contains("outcome unknown"));
            assert!(detail.contains(match mode {
                "timeout" => "deadline",
                "overflow" => "output limit",
                _ => "canceled",
            }));
        }
    }
}
