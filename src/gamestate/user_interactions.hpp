namespace sys {
void on_mouse_wheel(sys::state& state, int32_t x, int32_t y, key_modifiers mod, float amount); // an amount of 1.0 is one "click" of the wheel
// touch drag scrolling: should a drag starting at (x, y) (screen pixels) scroll a list?
// returns the screen pixels of finger movement per scroll step, -1 if it should scroll but the step is unknown,
// or 0 if the drag should act as a held mouse button instead (sliders, text boxes, window dragging)
float touch_scroll_step_at(sys::state& state, int32_t x, int32_t y);
// a finger tap (screen pixels) that lands on a window's background right next to a small control is moved onto it
void adjust_touch_tap(sys::state& state, int32_t& x, int32_t& y);
void process_dialog_boxes(sys::state& state);
void process_errorpopup_boxes(sys::state& state);
void open_diplomacy_window(sys::state& state, dcon::nation_id target);
}
