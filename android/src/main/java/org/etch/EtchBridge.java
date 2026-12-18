package org.etch;

import android.app.Activity;
import android.app.Application;
import android.content.ComponentCallbacks2;
import android.content.Context;
import android.content.res.Configuration;
import android.graphics.Insets;
import android.graphics.Rect;
import android.os.Build;
import android.os.Bundle;
import android.util.SparseIntArray;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewParent;
import android.view.WindowInsets;
import android.view.accessibility.AccessibilityEvent;
import android.view.accessibility.AccessibilityManager;
import android.view.accessibility.AccessibilityNodeInfo;
import android.view.accessibility.AccessibilityNodeProvider;
import java.lang.ref.WeakReference;
import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.atomic.AtomicBoolean;

/** Install from an SDL activity after loading the native Etch application library. */
public final class EtchBridge {
    private static volatile WeakReference<EtchProvider> activeProvider = new WeakReference<>(null);

    private EtchBridge() {}

    public static native void nativeSetKeyboardInsets(float top, float right, float bottom, float left);
    public static native void nativeNotifyLowMemory();
    private static native void nativeA11yBind();
    private static native void nativeA11yServiceActive(boolean active);
    public static native int nativeA11yNodeCount();
    public static native int nativeA11yHitTest(float xPx, float yPx);
    public static native int[] nativeA11yNodeIds(int parentId);
    public static native int[] nativeA11yNodeMeta(int nodeId);
    public static native String nativeA11yNodeText(int nodeId, boolean valueText);
    public static native String nativeA11yActionLabel(boolean increase);
    private static native boolean nativeA11ySetSelection(int nodeId, int anchor, int cursor);
    public static native boolean nativeA11yPerformAction(int nodeId, int etchAction);

    public static String queryLocale() {
        return java.util.Locale.getDefault().toLanguageTag();
    }

    /** Observe keyboard insets on the UI thread. Call once per activity. */
    @SuppressWarnings("deprecation") // API 24–29 insets and visible-frame fallback
    public static void attachKeyboardInsets(Activity activity) {
        final View decor = activity.getWindow().getDecorView();
        decor.setOnApplyWindowInsetsListener((view, insets) -> {
            if (Build.VERSION.SDK_INT >= 30) {
                final Insets ime = insets.getInsets(WindowInsets.Type.ime());
                nativeSetKeyboardInsets(ime.top, ime.right, ime.bottom, ime.left);
            }
            return view.onApplyWindowInsets(insets);
        });
        if (Build.VERSION.SDK_INT < 30) {
            final Rect visible = new Rect();
            final int[] location = new int[2];
            final int[] baseline = new int[3];
            decor.getViewTreeObserver().addOnGlobalLayoutListener(() -> {
                decor.getWindowVisibleDisplayFrame(visible);
                decor.getLocationOnScreen(location);
                final WindowInsets insets = decor.getRootWindowInsets();
                final int systemBottom = insets != null ? insets.getStableInsetBottom() : 0;
                final Configuration configuration = decor.getResources().getConfiguration();
                if (baseline[0] != configuration.screenWidthDp || baseline[1] != configuration.screenHeightDp) {
                    baseline[0] = configuration.screenWidthDp;
                    baseline[1] = configuration.screenHeightDp;
                    baseline[2] = 0;
                }
                // In adjustResize windows the decor itself may shrink to the visible frame.
                baseline[2] = Math.max(baseline[2], location[1] + decor.getHeight());
                final int covered = baseline[2] - visible.bottom - systemBottom;
                final float minimumImeHeight = 80.0f * decor.getResources().getDisplayMetrics().density;
                nativeSetKeyboardInsets(0, 0, covered >= minimumImeHeight ? covered : 0, 0);
            });
        }
        decor.requestApplyInsets();
    }

    /** Register once on the application, after loading the Etch library. */
    @SuppressWarnings("deprecation") // ComponentCallbacks2 supports the pre-API-35 memory events
    public static void registerMemoryCallbacks(Application application) {
        application.registerComponentCallbacks(new ComponentCallbacks2() {
            @Override public void onConfigurationChanged(Configuration configuration) {}
            @Override public void onLowMemory() { nativeNotifyLowMemory(); }
            @Override public void onTrimMemory(int level) {
                if (level != TRIM_MEMORY_UI_HIDDEN && level >= TRIM_MEMORY_RUNNING_LOW)
                    nativeNotifyLowMemory();
            }
        });
    }

    /** Call on the UI thread with the view that hosts the SDL surface. */
    public static void installAccessibilityDelegate(View view) {
        nativeA11yBind();
        final EtchProvider provider = new EtchProvider(view);
        activeProvider = new WeakReference<>(provider);
        final AccessibilityManager.AccessibilityStateChangeListener listener = enabled -> {
            if (activeProvider.get() == provider) nativeA11yServiceActive(enabled);
        };
        view.addOnAttachStateChangeListener(new View.OnAttachStateChangeListener() {
            @Override public void onViewAttachedToWindow(View host) {
                provider.manager.addAccessibilityStateChangeListener(listener);
                listener.onAccessibilityStateChanged(provider.manager.isEnabled());
            }
            @Override public void onViewDetachedFromWindow(View host) {
                provider.manager.removeAccessibilityStateChangeListener(listener);
                if (activeProvider.get() == provider) nativeA11yServiceActive(false);
            }
        });
        if (view.isAttachedToWindow()) {
            provider.manager.addAccessibilityStateChangeListener(listener);
            listener.onAccessibilityStateChanged(provider.manager.isEnabled());
        }
        view.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_YES);
        view.setAccessibilityDelegate(new View.AccessibilityDelegate() {
            @Override public AccessibilityNodeProvider getAccessibilityNodeProvider(View host) {
                return provider;
            }
        });
        view.setOnHoverListener((host, event) -> provider.onHover(event));
        onAccessibilityTreeChanged();
    }

    public static void onAccessibilityTreeChanged() {
        final EtchProvider provider = activeProvider.get();
        if (provider != null) provider.postTreeChange();
    }

    @SuppressWarnings("deprecation") // Accessibility announcements for live regions on API 24+
    public static void onAccessibilityAnnouncement(String text) {
        final EtchProvider provider = activeProvider.get();
        if (provider != null) provider.view.post(() -> provider.view.announceForAccessibility(text));
    }

    private static final class EtchProvider extends AccessibilityNodeProvider {
        private static final int HOST = View.NO_ID;
        private static final int NONE = 0;
        private static final int FOCUS = 0, PRESS = 1, INCREMENT = 2, DECREMENT = 3;
        private static final int EXPAND = 4, COLLAPSE = 5, DISMISS = 6, SCROLL_UP = 8, SCROLL_DOWN = 9;
        private static final AccessibilityNodeInfo.AccessibilityAction INCREASE =
            new AccessibilityNodeInfo.AccessibilityAction(0x01e70001, "Increase");
        private static final AccessibilityNodeInfo.AccessibilityAction DECREASE =
            new AccessibilityNodeInfo.AccessibilityAction(0x01e70002, "Decrease");
        final View view;
        private final AccessibilityManager manager;
        private final SparseIntArray etchToVirtual = new SparseIntArray();
        private final SparseIntArray virtualToEtch = new SparseIntArray();
        private final AtomicBoolean treeChangePosted = new AtomicBoolean();
        private int nextVirtual;
        private int accessibilityFocus;
        private int hovered;

        EtchProvider(View host) {
            view = host;
            manager = (AccessibilityManager) host.getContext().getSystemService(Context.ACCESSIBILITY_SERVICE);
        }

        // Etch IDs use all 32 bits. Android reserves virtual IDs for the host and undefined nodes.
        private final SparseIntArray selectionStart = new SparseIntArray();
        private final SparseIntArray selectionEnd = new SparseIntArray();

        private int virtualId(int etchId) {
            int id = etchToVirtual.get(etchId, NONE);
            if (id == NONE) {
                do {
                    if (nextVirtual == Integer.MAX_VALUE - 1) nextVirtual = 0;
                    id = ++nextVirtual;
                } while (virtualToEtch.indexOfKey(id) >= 0);
                etchToVirtual.put(etchId, id);
                virtualToEtch.put(id, etchId);
            }
            return id;
        }

        private boolean available(int mask, int action) {
            return (mask & (1 << action)) != 0;
        }

        private String roleClass(int role) {
            switch (role) {
                case 7: case 18: return "android.widget.Button";
                case 12: return "android.widget.ListView";
                case 14: case 36: return "android.widget.GridView";
                case 38: return "android.widget.RadioButton";
                case 39: return "android.widget.RadioGroup";
                case 19: return "android.widget.CheckBox";
                case 20: return "android.widget.Switch";
                case 21: case 22: return "android.widget.SeekBar";
                case 23: return "android.widget.ProgressBar";
                case 24: return "android.widget.Spinner";
                case 25: case 26: return "android.widget.EditText";
                case 17: case 29: case 30: return "android.widget.TextView";
                default: return "android.view.View";
            }
        }

        @Override
        @SuppressWarnings("deprecation") // Node obtain and parent bounds are needed by API 24–29
        public AccessibilityNodeInfo createAccessibilityNodeInfo(int id) {
            if (id == HOST) {
                final AccessibilityNodeInfo node = AccessibilityNodeInfo.obtain(view);
                view.onInitializeAccessibilityNodeInfo(node);
                final int[] children = nativeA11yNodeIds(0);
                if (children != null) for (int child : children) node.addChild(view, virtualId(child));
                return node;
            }
            final int etchId = virtualToEtch.get(id, NONE);
            if (etchId == NONE) return null;
            final int[] meta = nativeA11yNodeMeta(etchId);
            if (meta == null) return null;
            final int role = meta[0], state = meta[1], actions = meta[2];
            final AccessibilityNodeInfo node = AccessibilityNodeInfo.obtain();
            node.setSource(view, id);
            if (meta[7] == 0) node.setParent(view);
            else node.setParent(view, virtualId(meta[7]));
            node.setPackageName(view.getContext().getPackageName());
            node.setClassName(roleClass(role));
            final String label = nativeA11yNodeText(etchId, false);
            final String value = nativeA11yNodeText(etchId, true);
            final boolean editor = role == 25 || role == 26;
            node.setContentDescription(label);
            node.setText(value);
            node.setEditable(editor && (state & (1 << 7)) == 0);
            node.setEnabled((state & (1 << 6)) == 0);
            if (meta[10] >= 0)
                node.setCollectionInfo(AccessibilityNodeInfo.CollectionInfo.obtain(meta[10], meta[11], false));
            if (meta[12] >= 0)
                node.setCollectionItemInfo(AccessibilityNodeInfo.CollectionItemInfo.obtain(
                    meta[12], 1, meta[13], 1, false, (state & (1 << 4)) != 0));
            if (meta[8] >= 0) {
                if (selectionStart.indexOfKey(id) < 0) {
                    selectionStart.put(id, meta[8]);
                    selectionEnd.put(id, meta[9]);
                }
                node.setTextSelection(meta[8], meta[9]);
                if (node.isEnabled()) node.addAction(AccessibilityNodeInfo.ACTION_SET_SELECTION);
            }
            node.setSelected((state & (1 << 4)) != 0);
            node.setCheckable(role == 19 || role == 20 || role == 38);
            node.setContentInvalid((state & (1 << 14)) != 0);
            if ((state & (1 << 15)) != 0) {
                if (Build.VERSION.SDK_INT >= 30) node.setStateDescription("Mixed");
                else node.setContentDescription(label == null || label.isEmpty() ? "Mixed" : label + ", Mixed");
            }
            node.setChecked((state & (1 << 3)) != 0);
            node.setFocused((state & 1) != 0);
            node.setPassword((state & (1 << 10)) != 0);
            node.setMultiLine((state & (1 << 9)) != 0);
            node.setClickable(available(actions, PRESS));
            node.setScrollable(available(actions, SCROLL_UP) || available(actions, SCROLL_DOWN) ||
                available(actions, INCREMENT) || available(actions, DECREMENT));
            node.setFocusable(actions != 0 || (label != null && !label.isEmpty()) ||
                (value != null && !value.isEmpty()));
            if (Build.VERSION.SDK_INT >= 28) node.setHeading(role == 29);
            node.setAccessibilityFocused(id == accessibilityFocus);
            if (node.isFocusable()) {
                node.addAction(id == accessibilityFocus ? AccessibilityNodeInfo.ACTION_CLEAR_ACCESSIBILITY_FOCUS
                    : AccessibilityNodeInfo.ACTION_ACCESSIBILITY_FOCUS);
            }
            if (node.isEnabled()) {
                if (available(actions, FOCUS)) node.addAction(AccessibilityNodeInfo.ACTION_FOCUS);
                if (available(actions, PRESS)) node.addAction(AccessibilityNodeInfo.ACTION_CLICK);
                if (available(actions, SCROLL_UP) || available(actions, DECREMENT))
                    node.addAction(AccessibilityNodeInfo.ACTION_SCROLL_BACKWARD);
                if (available(actions, SCROLL_DOWN) || available(actions, INCREMENT))
                    node.addAction(AccessibilityNodeInfo.ACTION_SCROLL_FORWARD);
                if (available(actions, EXPAND)) node.addAction(AccessibilityNodeInfo.ACTION_EXPAND);
                if (available(actions, COLLAPSE)) node.addAction(AccessibilityNodeInfo.ACTION_COLLAPSE);
                if (available(actions, DISMISS)) node.addAction(AccessibilityNodeInfo.ACTION_DISMISS);
                if (available(actions, INCREMENT)) {
                    final String incLabel = nativeA11yActionLabel(true);
                    node.addAction((incLabel != null && !incLabel.isEmpty())
                        ? new AccessibilityNodeInfo.AccessibilityAction(INCREASE.getId(), incLabel)
                        : INCREASE);
                }
                if (available(actions, DECREMENT)) {
                    final String decLabel = nativeA11yActionLabel(false);
                    node.addAction((decLabel != null && !decLabel.isEmpty())
                        ? new AccessibilityNodeInfo.AccessibilityAction(DECREASE.getId(), decLabel)
                        : DECREASE);
                }
            }

            final Rect bounds = new Rect(meta[3], meta[4], meta[5], meta[6]);
            final Rect relative = new Rect(bounds);
            if (meta[7] != 0) {
                final int[] parent = nativeA11yNodeMeta(meta[7]);
                if (parent != null) relative.offset(-parent[3], -parent[4]);
            }
            node.setBoundsInParent(relative);
            final Rect clip = new Rect();
            final boolean visible = view.isShown() && view.getLocalVisibleRect(clip) && bounds.intersect(clip);
            final int[] location = new int[2];
            view.getLocationOnScreen(location);
            bounds.offset(location[0], location[1]);
            node.setBoundsInScreen(bounds);
            node.setVisibleToUser(visible);
            final int[] children = nativeA11yNodeIds(etchId);
            if (children != null) for (int child : children) node.addChild(view, virtualId(child));
            return node;
        }

        @Override
        public AccessibilityNodeInfo findFocus(int focus) {
            if (focus == AccessibilityNodeInfo.FOCUS_ACCESSIBILITY)
                return accessibilityFocus != NONE ? createAccessibilityNodeInfo(accessibilityFocus) : null;
            for (int i = 0; i < etchToVirtual.size(); ++i) {
                final int[] meta = nativeA11yNodeMeta(etchToVirtual.keyAt(i));
                if (meta != null && (meta[1] & 1) != 0) return createAccessibilityNodeInfo(etchToVirtual.valueAt(i));
            }
            return null;
        }

        @Override
        public List<AccessibilityNodeInfo> findAccessibilityNodeInfosByText(String text, int root) {
            final List<AccessibilityNodeInfo> found = new ArrayList<>();
            final ArrayList<Integer> pending = new ArrayList<>();
            pending.add(root == HOST ? NONE : virtualToEtch.get(root, NONE));
            final String needle = text.toLowerCase(java.util.Locale.ROOT);
            while (!pending.isEmpty()) {
                final int id = pending.remove(pending.size() - 1);
                if (id != NONE) {
                    final String label = nativeA11yNodeText(id, false);
                    final String value = nativeA11yNodeText(id, true);
                    if ((label != null && label.toLowerCase(java.util.Locale.ROOT).contains(needle)) ||
                        (value != null && value.toLowerCase(java.util.Locale.ROOT).contains(needle))) {
                        final AccessibilityNodeInfo node = createAccessibilityNodeInfo(virtualId(id));
                        if (node != null && node.isVisibleToUser()) found.add(node);
                    }
                }
                final int[] children = nativeA11yNodeIds(id);
                if (children != null) for (int child : children) pending.add(child);
            }
            return found;
        }

        @Override
        public boolean performAction(int id, int action, Bundle arguments) {
            if (id == HOST) return view.performAccessibilityAction(action, arguments);
            final int etchId = virtualToEtch.get(id, NONE);
            if (etchId == NONE) return false;
            if (action == AccessibilityNodeInfo.ACTION_ACCESSIBILITY_FOCUS) {
                if (accessibilityFocus == id || nativeA11yNodeMeta(etchId) == null) return false;
                if (accessibilityFocus != NONE) send(accessibilityFocus, AccessibilityEvent.TYPE_VIEW_ACCESSIBILITY_FOCUS_CLEARED);
                accessibilityFocus = id;
                send(id, AccessibilityEvent.TYPE_VIEW_ACCESSIBILITY_FOCUSED);
                return true;
            }
            if (action == AccessibilityNodeInfo.ACTION_CLEAR_ACCESSIBILITY_FOCUS) {
                if (accessibilityFocus != id) return false;
                accessibilityFocus = NONE;
                send(id, AccessibilityEvent.TYPE_VIEW_ACCESSIBILITY_FOCUS_CLEARED);
                return true;
            }

            if (action == AccessibilityNodeInfo.ACTION_SET_SELECTION) {
                final String start = AccessibilityNodeInfo.ACTION_ARGUMENT_SELECTION_START_INT;
                final String end = AccessibilityNodeInfo.ACTION_ARGUMENT_SELECTION_END_INT;
                if (arguments == null || (!arguments.containsKey(start) && !arguments.containsKey(end))) {
                    final int[] meta = nativeA11yNodeMeta(etchId);
                    return meta != null && nativeA11ySetSelection(etchId, meta[9], meta[9]);
                }
                return arguments.containsKey(start) && arguments.containsKey(end) &&
                    nativeA11ySetSelection(etchId, arguments.getInt(start), arguments.getInt(end));
            }
            final int nativeAction;
            if (action == INCREASE.getId()) nativeAction = INCREMENT;
            else if (action == DECREASE.getId()) nativeAction = DECREMENT;
            else switch (action) {
                case AccessibilityNodeInfo.ACTION_FOCUS: nativeAction = FOCUS; break;
                case AccessibilityNodeInfo.ACTION_CLICK: nativeAction = PRESS; break;
                case AccessibilityNodeInfo.ACTION_EXPAND: nativeAction = EXPAND; break;
                case AccessibilityNodeInfo.ACTION_COLLAPSE: nativeAction = COLLAPSE; break;
                case AccessibilityNodeInfo.ACTION_DISMISS: nativeAction = DISMISS; break;
                case AccessibilityNodeInfo.ACTION_SCROLL_FORWARD: nativeAction = SCROLL_DOWN; break;
                case AccessibilityNodeInfo.ACTION_SCROLL_BACKWARD: nativeAction = SCROLL_UP; break;
                default: return false;
            }
            boolean accepted = nativeA11yPerformAction(etchId, nativeAction);
            if (!accepted && nativeAction == SCROLL_DOWN) accepted = nativeA11yPerformAction(etchId, INCREMENT);
            if (!accepted && nativeAction == SCROLL_UP) accepted = nativeA11yPerformAction(etchId, DECREMENT);
            if (accepted && nativeAction == PRESS) send(id, AccessibilityEvent.TYPE_VIEW_CLICKED);
            return accepted;
        }

        boolean onHover(MotionEvent event) {
            if (!manager.isEnabled() || !manager.isTouchExplorationEnabled()) return false;
            final int action = event.getActionMasked();
            if (action != MotionEvent.ACTION_HOVER_ENTER && action != MotionEvent.ACTION_HOVER_MOVE &&
                action != MotionEvent.ACTION_HOVER_EXIT) return false;
            final int hit = action == MotionEvent.ACTION_HOVER_EXIT ? NONE
                : nativeA11yHitTest(event.getX(), event.getY());
            final int id = hit == NONE ? NONE : virtualId(hit);
            if (id != hovered) {
                final int old = hovered;
                hovered = id;
                if (id != NONE) send(id, AccessibilityEvent.TYPE_VIEW_HOVER_ENTER);
                if (old != NONE) send(old, AccessibilityEvent.TYPE_VIEW_HOVER_EXIT);
            }
            return true;
        }

        void postTreeChange() {
            if (treeChangePosted.compareAndSet(false, true) && !view.post(() -> {
                treeChangePosted.set(false);
                treeChanged();
            })) treeChangePosted.set(false);
        }

        private void treeChanged() {
            if (!manager.isEnabled()) return;
            for (int i = etchToVirtual.size() - 1; i >= 0; --i) {
                final int etchId = etchToVirtual.keyAt(i);
                final int id = etchToVirtual.valueAt(i);
                final int[] meta = nativeA11yNodeMeta(etchId);
                if (meta != null) {
                    if (meta[8] >= 0 && selectionStart.indexOfKey(id) >= 0 &&
                        (selectionStart.get(id) != meta[8] || selectionEnd.get(id) != meta[9])) {
                        selectionStart.put(id, meta[8]);
                        selectionEnd.put(id, meta[9]);
                        send(id, AccessibilityEvent.TYPE_VIEW_TEXT_SELECTION_CHANGED);
                    }
                    continue;
                }
                selectionStart.delete(id);
                selectionEnd.delete(id);
                if (accessibilityFocus == id) {
                    send(id, AccessibilityEvent.TYPE_VIEW_ACCESSIBILITY_FOCUS_CLEARED);
                    accessibilityFocus = NONE;
                }
                if (hovered == id) hovered = NONE;
                etchToVirtual.removeAt(i);
                virtualToEtch.delete(id);
            }
            send(HOST, AccessibilityEvent.TYPE_WINDOW_CONTENT_CHANGED);
        }

        @SuppressWarnings("deprecation") // AccessibilityEvent.obtain for API 24–29
        private void send(int id, int type) {
            final ViewParent parent = view.getParent();
            if (parent == null || !manager.isEnabled()) return;
            final AccessibilityEvent event = AccessibilityEvent.obtain(type);
            event.setPackageName(view.getContext().getPackageName());
            if (id == HOST) {
                event.setSource(view);
                event.setContentChangeTypes(AccessibilityEvent.CONTENT_CHANGE_TYPE_SUBTREE);
            } else {
                event.setSource(view, id);
                final int etchId = virtualToEtch.get(id, NONE);
                final int[] meta = nativeA11yNodeMeta(etchId);
                if (meta != null) {
                    event.setClassName(roleClass(meta[0]));
                    event.setContentDescription(nativeA11yNodeText(etchId, false));
                    if (type == AccessibilityEvent.TYPE_VIEW_TEXT_SELECTION_CHANGED) {
                        final String value = nativeA11yNodeText(etchId, true);
                        event.setFromIndex(meta[8]);
                        event.setToIndex(meta[9]);
                        event.setItemCount(value == null ? 0 : value.length());
                        if (value != null) event.getText().add(value);
                        event.setPassword((meta[1] & (1 << 10)) != 0);
                    }
                }
            }
            parent.requestSendAccessibilityEvent(view, event);
        }
    }
}
