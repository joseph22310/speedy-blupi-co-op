// Draws the picture of the game in the window. Compiled into screen_vs.h and screen_ps.h with:
//   fxc /T vs_4_0 /E VS /O3 /Vn g_screenVS /Fh screen_vs.h screen.hlsl
//   fxc /T ps_4_0 /E PS /O3 /Vn g_screenPS /Fh screen_ps.h screen.hlsl

Texture2D		picture : register(t0);
SamplerState	linearSampler : register(s0);

cbuffer Constants : register(b0)
{
	float2	size;	// size of the picture, in pixels
	float2	scale;	// pixels of the window for one pixel of the picture (1 or more)
};

// One big triangle that covers the whole viewport.

void VS(uint id : SV_VertexID, out float4 pos : SV_Position, out float2 uv : TEXCOORD0)
{
	uv  = float2((id << 1) & 2, id & 2);
	pos = float4(uv * float2(2, -2) + float2(-1, 1), 0, 1);
}

// The pixels of the picture stay sharp squares. With a whole number of window pixels for each
// one, this is an exact copy. Otherwise only the window pixels between two squares are mixed.
// The alpha is 1, or 0 where nothing is drawn in the layer of the counters (which is black there).

float4 PS(float4 pos : SV_Position, float2 uv : TEXCOORD0) : SV_Target
{
	float2 texel  = uv * size;
	float2 corner = floor(texel);
	float2 center = texel - corner - 0.5;
	float2 flat   = 0.5 - 0.5 / scale;
	float2 mix    = (center - clamp(center, -flat, flat)) * scale + 0.5;

	return picture.Sample(linearSampler, (corner + mix) / size);
}
