shader_type canvas_item;
render_mode unshaded;

uniform vec2 atlas_grid;

void vertex() {
	vec2 cell = floor(INSTANCE_CUSTOM.xy * 255.0 + 0.5);
	UV = (cell + UV) / atlas_grid;
	// The archive stores grayscale blood. Both Switchyard skins tint it red.
	COLOR.gb *= INSTANCE_CUSTOM.z;
}
