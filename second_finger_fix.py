#!/usr/bin/env python3
# รันในโฟลเดอร์ repo (~/soh-931): python3 second_finger_fix.py
# แก้: กด A หรือ B (หรือ X/Y) ค้างไว้ แล้วแตะจอยอนาล็อก/พื้นที่หมุนกล้อง จอยไม่ขยับ
# สาเหตุ: กลุ่มปุ่มหน้า (action_button_cluster) ใหญ่เต็มจอ พอมีนิ้วแรกกดปุ่มค้างอยู่ Android ส่งนิ้วที่สองทั้งหมด
#         ไปให้กลุ่มนั้น ไม่ผ่านไปถึงจอยที่อยู่ข้างใต้ (ถ้ากดจอยก่อนแล้วค่อยกดปุ่มจะใช้ได้อยู่แล้ว)
# วิธีแก้: ถ้านิ้วที่สองลงบนพื้นที่ซ้าย/ขวาโดยไม่ได้โดนปุ่มใดๆ ขณะที่นิ้วอื่นกดปุ่มหน้าอยู่ ให้ส่งนิ้วนั้นไปที่
#         พื้นที่จอย/กล้องโดยตรง
import sys
P = 'Android/app/src/main/java/com/dishii/soh/MainActivity.java'
try: raw = open(P, 'rb').read().decode('utf-8')
except OSError: sys.exit('!! ไม่เจอ %s  กรุณารันในโฟลเดอร์ repo' % P)
crlf = '\r\n' in raw; s = raw.replace('\r\n', '\n')
if 'routedPointerAreas' in s:
    sys.exit('มีแล้ว ไม่ต้องรันซ้ำ')

ANCHOR = '    // A Button that only has a touch listener is still "clickable", and View.onTouchEvent() answers true for any\n'
if s.count(ANCHOR) != 1:
    sys.exit('!! หาจุดแก้ไม่เจอ (%d)  ยังไม่ได้เขียนไฟล์' % s.count(ANCHOR))

NEW = r'''    // ---------------------------------------------------------------------------------------------------------
    // A finger on the stick / camera area while A, B, X or Y is held.
    // The face-button cluster covers the whole screen, so while one of its buttons is held it is already a touch
    // target and Android gives it every later finger, even one that lands outside the buttons: that finger never
    // reached the stick area underneath. Here such a finger is passed on to the stick or camera area by hand.
    // ---------------------------------------------------------------------------------------------------------
    private final android.util.SparseArray<View> routedPointerAreas = new android.util.SparseArray<>(); // pointer id -> area
    private final android.util.SparseBooleanArray facePointers = new android.util.SparseBooleanArray(); // fingers on A/B/X/Y
    private long routedDownTime;

    @Override
    public boolean dispatchTouchEvent(MotionEvent ev) {
        if (overlayView == null || !TouchAreaEnabled || touchEditMode || overlayView.getVisibility() != View.VISIBLE) {
            if (routedPointerAreas.size() > 0 || facePointers.size() > 0) {
                routedPointerAreas.clear();
                facePointers.clear();
            }
            return super.dispatchTouchEvent(ev);
        }
        final int action = ev.getActionMasked();
        final int actionIndex = ev.getActionIndex();
        switch (action) {
            case MotionEvent.ACTION_DOWN:
            case MotionEvent.ACTION_POINTER_DOWN: {
                if (action == MotionEvent.ACTION_DOWN) {
                    routedPointerAreas.clear();
                    facePointers.clear();
                }
                final int id = ev.getPointerId(actionIndex);
                final int x = (int) ev.getX(actionIndex);
                final int y = (int) ev.getY(actionIndex);
                if (isOverButtonIn(overlayView.findViewById(R.id.action_button_cluster), x, y)) {
                    facePointers.put(id, true);
                } else if (action == MotionEvent.ACTION_POINTER_DOWN && facePointers.size() > 0
                        && !isOverButtonIn(overlayView, x, y)) {
                    View area = touchAreaAt(x, y);
                    if (area != null && routedPointerAreas.indexOfValue(area) < 0) {
                        routedPointerAreas.put(id, area);
                        routedDownTime = ev.getEventTime();
                        dispatchToArea(area, ev, actionIndex, MotionEvent.ACTION_DOWN);
                        return true; // the buttons never see this finger
                    }
                }
                break;
            }
            case MotionEvent.ACTION_MOVE: {
                for (int i = 0; i < routedPointerAreas.size(); i++) {
                    int idx = ev.findPointerIndex(routedPointerAreas.keyAt(i));
                    if (idx >= 0) {
                        dispatchToArea(routedPointerAreas.valueAt(i), ev, idx, MotionEvent.ACTION_MOVE);
                    }
                }
                break; // the other fingers carry on as usual
            }
            case MotionEvent.ACTION_POINTER_UP: {
                final int id = ev.getPointerId(actionIndex);
                facePointers.delete(id);
                View area = routedPointerAreas.get(id);
                if (area != null) {
                    routedPointerAreas.remove(id);
                    dispatchToArea(area, ev, actionIndex, MotionEvent.ACTION_UP);
                    return true;
                }
                break;
            }
            case MotionEvent.ACTION_UP: {
                View area = routedPointerAreas.get(ev.getPointerId(actionIndex));
                if (area != null) {
                    dispatchToArea(area, ev, actionIndex, MotionEvent.ACTION_UP);
                }
                routedPointerAreas.clear();
                facePointers.clear();
                break;
            }
            case MotionEvent.ACTION_CANCEL: {
                for (int i = 0; i < routedPointerAreas.size(); i++) {
                    int idx = Math.max(0, ev.findPointerIndex(routedPointerAreas.keyAt(i)));
                    dispatchToArea(routedPointerAreas.valueAt(i), ev, idx, MotionEvent.ACTION_CANCEL);
                }
                routedPointerAreas.clear();
                facePointers.clear();
                break;
            }
            default:
                break;
        }
        return super.dispatchTouchEvent(ev);
    }

    // x, y are window coordinates, like the ones MotionEvent gives to the activity.
    private boolean isOverButtonIn(View root, int x, int y) {
        if (root == null || root.getVisibility() != View.VISIBLE) {
            return false;
        }
        if (root instanceof Button) {
            Rect r = new Rect();
            return root.getGlobalVisibleRect(r) && r.contains(x, y);
        }
        if (root instanceof android.view.ViewGroup) {
            android.view.ViewGroup group = (android.view.ViewGroup) root;
            for (int i = 0; i < group.getChildCount(); i++) {
                if (isOverButtonIn(group.getChildAt(i), x, y)) {
                    return true;
                }
            }
        }
        return false;
    }

    private View touchAreaAt(int x, int y) {
        int[] ids = { R.id.left_screen_area, R.id.right_screen_area };
        int[] loc = new int[2];
        for (int id : ids) {
            View area = overlayView.findViewById(id);
            if (area == null || area.getVisibility() != View.VISIBLE) {
                continue;
            }
            area.getLocationInWindow(loc);
            if (x >= loc[0] && x < loc[0] + area.getWidth() && y >= loc[1] && y < loc[1] + area.getHeight()) {
                return area;
            }
        }
        return null;
    }

    // Hand one finger to a touch area as if it were the only finger on the screen.
    private void dispatchToArea(View area, MotionEvent src, int pointerIndex, int action) {
        int[] loc = new int[2];
        area.getLocationInWindow(loc);
        MotionEvent e = MotionEvent.obtain(routedDownTime, src.getEventTime(), action, src.getX(pointerIndex),
                src.getY(pointerIndex), 0);
        e.offsetLocation(-loc[0], -loc[1]); // x, y become the area's own; the raw position stays the window's
        area.dispatchTouchEvent(e);
        e.recycle();
    }

'''
s = s.replace(ANCHOR, NEW + ANCHOR)
open(P, 'wb').write((s.replace('\n', '\r\n') if crlf else s).encode('utf-8'))
print('เรียบร้อย: กด A/B ค้างแล้วแตะจอยอนาล็อกหรือหมุนกล้องได้แล้ว')
