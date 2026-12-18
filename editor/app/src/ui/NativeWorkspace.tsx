import { useEffect, useState } from "react";
import { invoke } from "@tauri-apps/api/core";
import "./native-workspace.css";

type Status = { running: boolean; pid?: number; log: string };
type Project = { path: string; documents: { name: string; path: string; content: Record<string, unknown> }[] };
type Entry = { name: string; kind: string; data: unknown };
const initial = { running: false, log: "" };

export default function NativeWorkspace(): JSX.Element {
  const [executable, setExecutable] = useState(localStorage.getItem("fate.native.executable") ?? "");
  const [project, setProject] = useState(localStorage.getItem("fate.native.project") ?? "");
  const [status, setStatus] = useState<Status>(initial);
  const [opened, setOpened] = useState<Project | null>(null);
  const [selected, setSelected] = useState<Entry | null>(null);
  const [error, setError] = useState("");
  const [busy, setBusy] = useState(false);
  const [settings, setSettings] = useState(false);
  const [bottom, setBottom] = useState("assets");
  const [filter, setFilter] = useState("");
  const [menu, setMenu] = useState("");
  const [consoleVisible, setConsoleVisible] = useState(true);
  useEffect(() => {
    let active = true;
    const refresh = async () => {
      try { const next = await invoke<Status>("native_status"); if (active) setStatus(next); }
      catch (e) { if (active) setError(String(e)); }
    };
    void refresh();
    const timer = window.setInterval(() => { void refresh(); }, 1000);
    return () => { active = false; window.clearInterval(timer); };
  }, []);
  const openProject = async () => {
    setBusy(true); setError(""); setMenu("");
    try {
      const data = await invoke<Project>("native_project", { project });
      setOpened(data); setSelected({ name: "Project", kind: "项目", data: data.documents[0]?.content });
      localStorage.setItem("fate.native.project", project); setSettings(false);
    } catch (e) { setError(String(e)); setSettings(true); }
    finally { setBusy(false); }
  };
  const run = async (command: string) => {
    setBusy(true); setError(""); setMenu("");
    try {
      localStorage.setItem("fate.native.executable", executable);
      localStorage.setItem("fate.native.project", project);
      await invoke(command, { executable, project });
      setStatus(await invoke<Status>("native_status"));
    } catch (e) { setError(String(e)); }
    finally { setBusy(false); }
  };
  const restart = async () => {
    setBusy(true); setError("");
    try {
      await invoke("native_stop");
      await invoke("native_start", { executable, project });
      setStatus(await invoke<Status>("native_status"));
    } catch (e) { setError(String(e)); }
    finally { setBusy(false); }
  };
  const recipe = opened?.documents.find((d) => d.name === "Recipe");
  const steps = Array.isArray(recipe?.content.steps) ? recipe.content.steps as Record<string, unknown>[] : [];
  const entries: Entry[] = [
    ...(recipe?.content.player_spawn_meters ? [{ name: "Player", kind: "出生点", data: { position_meters: recipe.content.player_spawn_meters } }] : []),
    ...steps.map((data, i) => ({ name: String(data.brick ?? "Entity") + " " + (i + 1), kind: "Brick", data })),
  ];
  const assets = opened?.documents.filter((d) => d.name !== "Recipe") ?? [];
  const title = project.split("/").pop() || "未打开项目";
  const fields = selected?.data && typeof selected.data === "object" ? Object.entries(selected.data as Record<string, unknown>) : [];
  return <main className="fate-editor">
    <header className="menu-bar">
      <strong className="brand">F<span>FATE ENGINE</span></strong>
      {["文件", "视图", "运行", "帮助"].map((item) => <div className="menu-anchor" key={item}>
        <button aria-expanded={menu === item} onClick={() => setMenu(menu === item ? "" : item)}>{item}</button>
        {menu === item && <div className="menu-popup">
          {item === "文件" && <><button onClick={() => { setSettings(true); setMenu(""); }}>打开原生项目…</button><button onClick={() => { void openProject(); }}>重新读取项目</button></>}
          {item === "视图" && <><button onClick={() => { setConsoleVisible(!consoleVisible); setMenu(""); }}>{consoleVisible ? "隐藏" : "显示"}底部面板</button><button onClick={() => { setSettings(true); setMenu(""); }}>运行配置…</button></>}
          {item === "运行" && <><button disabled={busy || status.running || !executable || !project} onClick={() => { void run("native_start"); }}>运行项目</button><button disabled={busy || !status.running} onClick={() => { void run("native_stop"); }}>停止运行</button></>}
          {item === "帮助" && <div className="menu-note">Fate Native 工作区<br />Tauri · React<br />WASD 移动 · 空格跳跃<br />E 交互 · 右键环绕相机<br />F5 保存 · F9 恢复</div>}
        </div>}
      </div>)}
      <span className="project-title">{title}</span><span className="native-badge">NATIVE</span>
    </header>
    <div className="tool-bar">
      <button className="open-button" onClick={() => setSettings(true)}>▱ 打开项目</button>
      <span className="tool-divider" /><span className="tool-label">项目工作区</span>
      <div className="play-controls">
        <button title="启动独立 Native 窗口" className={status.running ? "running" : ""} disabled={busy || status.running || !project || !executable} onClick={() => { void run("native_start"); }}>▶ 运行</button>
        <button disabled={busy || !status.running} onClick={() => { void run("native_stop"); }}>■ 停止</button>
        <button disabled={busy || !status.running} onClick={() => { void restart(); }}>↻ 重启</button>
      </div>
      <button className="settings-button" onClick={() => setSettings(true)}>⚙ 运行配置</button>
    </div>
    <div className="workspace">
      <aside className="hierarchy panel">
        <div className="panel-header">层级 <span>HIERARCHY</span></div>
        <div className="panel-tools"><input aria-label="筛选场景实体" placeholder="搜索实体…" value={filter} onChange={(e: {currentTarget: HTMLInputElement}) => setFilter(e.currentTarget.value)} /></div>
        <button className="tree-root" onClick={() => setSelected({ name: title, kind: "项目", data: opened?.documents[0]?.content })}>▾ ◇ {recipe ? String(recipe.content.id) : "场景"}</button>
        {entries.filter((e) => e.name.toLowerCase().includes(filter.toLowerCase())).map((entry) => <button key={entry.name} className={"tree-row " + (selected?.name === entry.name ? "selected" : "")} onClick={() => setSelected(entry)}>◇ <span>{entry.name}</span><small>{entry.kind}</small></button>)}
        {!opened && <div className="panel-empty">打开项目后显示 Recipe 实体。</div>}
        {opened && !entries.length && <div className="panel-empty">此项目未声明场景实体。</div>}
        <div className="hierarchy-footer">{entries.length} 个实体</div>
      </aside>
      <section className="viewport panel">
        <div className="panel-header"><strong>场景</strong><span>SCENE / NATIVE</span><span className="viewport-status">{status.running ? "● 运行中" : "○ 编辑模式"}</span></div>
        <div className="viewport-toolbar"><span>{opened ? "项目已读取" : "等待项目"}</span><span>坐标系 Y ↑ · 米</span></div>
        <div className="viewport-content">
          <div className="axis"><b>Y</b><i>Z</i><em>X</em></div>
          <div className="viewport-message"><span className="viewport-symbol">◇</span><h1>{status.running ? "Native Runtime 已运行" : "原生场景工作区"}</h1>
            <p>{status.running ? "游戏画面显示在独立 Native 窗口中。" : "打开 Fate 项目，读取实体、资产和风格配置。"}</p>
            <p className="muted">嵌入式 3D 视口尚未接入。</p>
            {!opened && <button className="primary" onClick={() => setSettings(true)}>打开项目…</button>}
          </div>
        </div>
        <div className="viewport-footer"><span>{recipe ? String(recipe.content.id) : "未加载场景"}</span><span>{status.pid ? "PID " + status.pid : "Runtime 已停止"}</span></div>
      </section>
      <aside className="inspector panel">
        <div className="panel-header">属性 <span>INSPECTOR</span></div>
        {selected ? <><div className="inspector-title"><span>◇</span><div><strong>{selected.name}</strong><small>{selected.kind} · 只读</small></div></div>
          <div className="property-group">▾ 数据属性</div>{fields.map(([key, value]) => <div className="property-row" key={key}><label>{key}</label><pre>{typeof value === "object" ? JSON.stringify(value, null, 2) : String(value)}</pre></div>)}
        </> : <div className="panel-empty">选择实体或资产以查看属性。</div>}
      </aside>
      {consoleVisible && <section className="bottom-panel panel">
        <div className="bottom-tabs"><button className={bottom === "assets" ? "active" : ""} onClick={() => setBottom("assets")}>▤ 项目资源</button><button className={bottom === "console" ? "active" : ""} onClick={() => setBottom("console")}>≡ 控制台 {error ? "●" : ""}</button><span>{opened ? opened.path : "尚未打开项目"}</span></div>
        {bottom === "assets" ? <div className="asset-browser"><nav>▾ 项目<br /><span>　 配置与资产</span></nav><div className="asset-files">{assets.map((d) => <button key={d.path} onClick={() => setSelected({ name: d.name, kind: "项目文档", data: d.content })}><span>▧</span><strong>{d.name}</strong><small>{d.path.split("/").pop()}</small></button>)}{!opened && <p>项目读取后在这里浏览资产清单、依赖锁和渲染配置。</p>}</div></div> :
          <div className="console-output">{error && <p role="alert" className="error">{error}</p>}<pre>{status.log || "尚无运行日志。启动 Native Runtime 后显示输出。"}</pre></div>}
      </section>}
    </div>
    <footer className="status-bar"><span className={error ? "error" : ""}>{error || (busy ? "正在处理…" : status.running ? "● Native Runtime 运行中" : "就绪")}</span><span>SDL3 · Flecs · Jolt · bgfx</span></footer>
    {settings && <div className="dialog-backdrop"><section role="dialog" aria-modal="true" aria-label="原生项目配置" className="config-dialog">
      <div className="panel-header">原生项目配置<button onClick={() => setSettings(false)} aria-label="关闭配置">×</button></div>
      <div className="dialog-body"><label>Fate 项目 JSON<input value={project} onChange={(e: {currentTarget: HTMLInputElement}) => setProject(e.currentTarget.value)} placeholder="/项目/native/fixtures/navigation.project.json" /></label>
        <label>Native Runtime 可执行文件<input value={executable} onChange={(e: {currentTarget: HTMLInputElement}) => setExecutable(e.currentTarget.value)} placeholder="/项目/build/native/fate_native_room" /></label>
        <p>项目读取会加载 Recipe、依赖锁、资产清单和风格配置。运行时负责完整资产校验。</p>{error && <p role="alert" className="error">{error}</p>}
      </div><div className="dialog-actions"><button onClick={() => setSettings(false)}>取消</button><button className="primary" disabled={busy || !project} onClick={() => { void openProject(); }}>打开项目</button></div>
    </section></div>}
  </main>;
}
