mod installation;
use perastage_mcp::{PerastageMcp, ProcessCliBackend};
use rmcp::{ServiceExt, transport::stdio};

#[tokio::main]
async fn main() -> Result<(), Box<dyn std::error::Error>> {
    if let Some(arg) = std::env::args_os().nth(1) {
        if arg == "--version" {
            println!("perastage-mcp {}", include_str!("../../../VERSION").trim());
            return Ok(());
        }
        return Err("Usage: perastage-mcp [--version]".into());
    }
    let server = PerastageMcp::new(ProcessCliBackend::new(installation::cli()?));
    server.serve(stdio()).await?.waiting().await?;
    Ok(())
}
