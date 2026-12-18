use serde::Serialize;
use std::{fs::{self, File}, path::PathBuf, process::{Child, Command, Stdio}, sync::Mutex};
use tauri::Manager;

#[derive(Default)]
pub struct NativeRuntime(Mutex<Option<Child>>);

impl Drop for NativeRuntime {
    fn drop(&mut self) {
        if let Ok(child) = self.0.get_mut() {
            if let Some(mut process) = child.take() {
                let _ = process.kill();
                let _ = process.wait();
            }
        }
    }
}

#[derive(Serialize)]
pub struct NativeStatus {
    running: bool,
    pid: Option<u32>,
    log: String,
}

fn log_path(app: &tauri::AppHandle) -> Result<PathBuf, String> {
    Ok(app.path().app_log_dir().map_err(|e| e.to_string())?.join("native-runtime.log"))
}

#[tauri::command]
pub fn native_status(app: tauri::AppHandle, state: tauri::State<'_, NativeRuntime>) -> Result<NativeStatus, String> {
    let mut child = state.0.lock().map_err(|e| e.to_string())?;
    if let Some(process) = child.as_mut() {
        if process.try_wait().map_err(|e| e.to_string())?.is_some() { *child = None; }
    }
    let path = log_path(&app)?;
    let log = fs::read_to_string(path).unwrap_or_default();
    let log = log.lines().rev().take(100).collect::<Vec<_>>().into_iter().rev().collect::<Vec<_>>().join("\n");
    Ok(NativeStatus { running: child.is_some(), pid: child.as_ref().map(Child::id), log })
}

#[tauri::command]
pub fn native_start(app: tauri::AppHandle, state: tauri::State<'_, NativeRuntime>, executable: String, project: String) -> Result<(), String> {
    let executable = PathBuf::from(executable).canonicalize().map_err(|e| e.to_string())?;
    let project = PathBuf::from(project).canonicalize().map_err(|e| e.to_string())?;
    if !executable.is_file() || !project.is_file() { return Err("请选择 Native Runtime 可执行文件和项目 JSON".into()); }
    let mut child = state.0.lock().map_err(|e| e.to_string())?;
    if let Some(process) = child.as_mut() {
        if process.try_wait().map_err(|e| e.to_string())?.is_none() { return Err("Native Runtime 已在运行".into()); }
        *child = None;
    }
    let path = log_path(&app)?;
    fs::create_dir_all(path.parent().unwrap()).map_err(|e| e.to_string())?;
    let log = File::create(path).map_err(|e| e.to_string())?;
    let stderr = log.try_clone().map_err(|e| e.to_string())?;
    *child = Some(Command::new(executable).arg("--view-project").arg(project)
        .stdin(Stdio::null()).stdout(log).stderr(stderr).spawn().map_err(|e| e.to_string())?);
    Ok(())
}

#[tauri::command]
pub fn native_stop(state: tauri::State<'_, NativeRuntime>) -> Result<(), String> {
    let mut child = state.0.lock().map_err(|e| e.to_string())?;
    if let Some(mut process) = child.take() {
        if process.try_wait().map_err(|e| e.to_string())?.is_none() {
            process.kill().map_err(|e| e.to_string())?;
        }
        process.wait().map_err(|e| e.to_string())?;
    }
    Ok(())
}

#[derive(Serialize)]
pub struct ProjectDocument {
    name: String,
    path: String,
    content: serde_json::Value,
}
#[derive(Serialize)]
pub struct NativeProject {
    path: String,
    documents: Vec<ProjectDocument>,
}

#[tauri::command]
pub fn native_project(project: String) -> Result<NativeProject, String> {
    let path = PathBuf::from(project).canonicalize().map_err(|e| e.to_string())?;
    let read = |name: &str, file: &std::path::Path| -> Result<ProjectDocument, String> {
        let text = fs::read_to_string(file).map_err(|e| format!("{}: {e}", file.display()))?;
        let content: serde_json::Value = serde_json::from_str(&text).map_err(|e| format!("{}: {e}", file.display()))?;
        if !content.is_object() { return Err(format!("{}: expected JSON object", file.display())); }
        Ok(ProjectDocument { name: name.into(), path: file.to_string_lossy().into_owned(), content })
    };
    let root = read("Project", &path)?;
    if root.content["version"] != 1 { return Err("仅支持 Fate Project v1".into()); }
    let mut documents = Vec::new();
    for (field, label) in [("recipe", "Recipe"), ("brick_lockfile", "Brick Lock"), ("asset_manifest", "Asset Manifest"),
        ("anime_ramp_profile", "Anime Ramp"), ("anime_lighting_profile", "Lighting")] {
        if let Some(reference) = root.content.get(field) {
            let reference = PathBuf::from(reference.as_str().ok_or("项目文档引用必须是相对路径字符串")?);
            if reference.has_root() { return Err("项目文档引用必须使用相对路径".into()); }
            let file = path.parent().ok_or("项目路径缺少目录")?.join(reference).canonicalize().map_err(|e| e.to_string())?;
            documents.push(read(label, &file)?);
        }
    }
    documents.insert(0, root);
    Ok(NativeProject { path: path.to_string_lossy().into_owned(), documents })
}
