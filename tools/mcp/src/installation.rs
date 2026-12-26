use std::path::{Path, PathBuf};

fn executable(path: &Path) -> bool {
    if !path.is_absolute() || !path.is_file() {
        return false;
    }
    #[cfg(unix)]
    {
        use std::os::unix::fs::PermissionsExt;
        path.metadata()
            .is_ok_and(|m| m.permissions().mode() & 0o111 != 0)
    }
    #[cfg(windows)]
    {
        path.extension()
            .is_some_and(|ext| ext.eq_ignore_ascii_case(std::ffi::OsStr::new("exe")))
    }
}

fn resolve(
    explicit: Option<PathBuf>,
    server: &Path,
    path: impl Iterator<Item = PathBuf>,
) -> Result<PathBuf, &'static str> {
    let name = if cfg!(windows) {
        "perastage-cli.exe"
    } else {
        "perastage-cli"
    };
    if let Some(file) = explicit {
        return executable(&file)
            .then_some(file)
            .ok_or("PERASTAGE_CLI must point to an existing absolute CLI executable.");
    }
    let sibling = server
        .canonicalize()
        .map_err(|_| "Cannot locate the MCP installation.")?
        .with_file_name(name);
    if executable(&sibling) {
        return Ok(sibling);
    }
    path.filter(|dir| dir.is_absolute())
        .map(|dir| dir.join(name))
        .find(|file| executable(file))
        .ok_or("Install perastage-cli beside perastage-mcp or set PERASTAGE_CLI.")
}

pub fn cli() -> Result<PathBuf, &'static str> {
    let server = std::env::current_exe().map_err(|_| "Cannot locate perastage-mcp.")?;
    resolve(
        std::env::var_os("PERASTAGE_CLI").map(PathBuf::from),
        &server,
        std::env::split_paths(&std::env::var_os("PATH").unwrap_or_default()),
    )
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn relocated_installation() {
        let root = std::env::temp_dir().join(format!("Perastage 灯 {}", std::process::id()));
        std::fs::create_dir_all(root.join("bin")).unwrap();
        let server = root.join("bin/server");
        let name = if cfg!(windows) {
            "perastage-cli.exe"
        } else {
            "perastage-cli"
        };
        let sibling = root.join("bin").join(name);
        let other = root.join(name);
        for file in [&server, &other] {
            std::fs::write(file, []).unwrap();
            #[cfg(unix)]
            {
                use std::os::unix::fs::PermissionsExt;
                std::fs::set_permissions(file, std::fs::Permissions::from_mode(0o700)).unwrap();
            }
        }
        let lookup = |override_path| {
            resolve(
                override_path,
                &server,
                [PathBuf::from("."), root.clone()].into_iter(),
            )
        };
        assert_eq!(lookup(None).unwrap(), other);
        std::fs::copy(&other, &sibling).unwrap();
        assert_eq!(lookup(None).unwrap(), sibling.canonicalize().unwrap());
        assert_eq!(lookup(Some(other.clone())).unwrap(), other);
        assert!(lookup(Some(root.join("absent"))).is_err());
        assert!(lookup(Some(PathBuf::from(name))).is_err());
        #[cfg(unix)]
        {
            let link = root.join("link");
            std::os::unix::fs::symlink(&server, &link).unwrap();
            assert_eq!(
                resolve(None, &link, std::iter::empty()).unwrap(),
                sibling.canonicalize().unwrap()
            );
        }
        std::fs::remove_dir_all(root).unwrap();
    }
}
