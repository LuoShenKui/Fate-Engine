import { createRoot } from "react-dom/client";
import NativeWorkspace from "./ui/NativeWorkspace";

const root = document.querySelector<HTMLDivElement>("#app");
if (!root) throw new Error("缺少编辑器根节点");
createRoot(root).render(<NativeWorkspace />);
