using System;
using System.Reflection;
using UnityEngine;
using Object = UnityEngine.Object;

// Edit-time fault injection only, on a disposable copy with Lit.mat withheld.
public static class RoomGuardCheck
{
    public static void Run()
    {
        if (Resources.Load<Material>("Lit"))
            throw new InvalidOperationException("Expected missing Lit");
        var root = new GameObject("GuardCheck");
        var camera = Camera.main;
        try
        {
            var controls = root.AddComponent<RoomControls>();
            var type = typeof(RoomControls);
            const BindingFlags instance = BindingFlags.NonPublic | BindingFlags.Instance;
            type.GetMethod("UpgradePrimitives", BindingFlags.NonPublic | BindingFlags.Static)
                .Invoke(null, null);
            if (camera) camera.enabled = false;
            if (Camera.main) throw new InvalidOperationException("Expected missing camera");
            var bind = type.GetMethod("BindCamera", instance);
            var view = type.GetField("view", instance);
            bind.Invoke(controls, null);
            if (view.GetValue(controls) != null) throw new InvalidOperationException("Unexpected camera");
            type.GetMethod("LateUpdate", instance).Invoke(controls, null);
            var replacement = root.AddComponent<Camera>();
            root.tag = "MainCamera";
            bind.Invoke(controls, null);
            if ((Transform)view.GetValue(controls) != replacement.transform)
                throw new InvalidOperationException("Camera recovery failed");
            Debug.Log("Room guards OK: missing Lit, missing camera, camera recovery");
        }
        finally
        {
            Object.DestroyImmediate(root);
            if (camera) camera.enabled = true;
        }
    }
}
