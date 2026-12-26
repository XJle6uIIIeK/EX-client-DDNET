#version 450
#extension GL_ARB_separate_shader_objects : enable

layout (std140, set = 0, binding = 1) uniform SRingParams {
	vec4 gRingParams;
} gRing;

layout (location = 0) noperspective in vec2 TexCoord;
layout (location = 1) noperspective in vec4 Tint;
layout (location = 0) out vec4 FragClr;

// EX effects share the untextured, rotated quad pipeline. Keep ordinary rings unchanged.
float fxHash(float x)
{
	return fract(sin(x * 73.17 + 1.7) * 43758.54);
}

mat2 fxRot(float a)
{
	return mat2(cos(a), -sin(a), sin(a), cos(a));
}

float fxMask(float d, float aa, float glow)
{
	return 1.0 - smoothstep(-aa, aa, d) + glow * exp(-max(0.0, d) * 22.0);
}

vec4 fxShade(vec4 params)
{
	int kind = int(params.y) - 128;
	float t = params.x;
	float glow = (params.w - 16777216.0) / 200.0;
	vec3 endColor = mod(floor(params.z / vec3(65536.0, 256.0, 1.0)), 256.0) / 255.0;
	vec2 p = 2.0 * TexCoord - 1.0;
	float r = length(p);
	float aa = max(0.002, 0.65 * length(fwidth(p)));
	float a = atan(p.y, p.x + 0.00001);
	float v = 0.0;
	float grad = r;
	float turn = 6.283185 * t;
	if(kind < 5)
	{
		// Lightning, energy pulses, plasma, tracer and flame.
		float u = TexCoord.x;
		float y = p.y;
		float wave = sin(u*29.0-turn) * 0.14 + sin(u*81.0+turn*2.0)*0.08;
		float w = 0.065;
		if(kind == 0)
		{
			float n = u * 18.0;
			float seed = floor(t*12.0)*31.0;
			y += sin(u*3.14159)*(wave + 0.65*(mix(fxHash(floor(n)+seed), fxHash(floor(n)+seed+1.0), fract(n))-0.5));
		}
		if(kind == 1) w += 0.20 * pow(0.5+0.5*cos(18.84956*u-turn), 6.0);
		if(kind == 2) { y += wave*0.5; w += 0.11; }
		if(kind == 3) w = 0.25*u;
		if(kind == 4) { y += wave*(1.0-u); w = u*(0.42+wave); }
		v = fxMask(abs(y)-w, max(fwidth(y)*0.55, 0.01), glow);
		v *= smoothstep(0.0, 0.035, u) * (1.0-smoothstep(0.97,1.0,u));
		if(kind >= 3) v *= u;
		grad = clamp(abs(y)*3.2 + 0.25*sin(turn-u*12.566),0.0,1.0);
	}
	else if(kind <= 11)
	{
		// Shockwave, paired vortex, singularity, hologram, crystallization, crown, smoke.
		float d = abs(r - (0.12+0.74*t))-0.035*(1.1-t);
		if(kind == 6 || kind == 7)
		{
			float spiral = sin(3.0*a + r*14.0 - turn*2.0);
			d = abs(r-0.61-0.08*spiral)-0.035;
			v += 0.55*(1.0-smoothstep(0.2,0.7,r))*pow(0.5+0.5*spiral,2.0);
			if(kind == 7 && r < 0.47) return vec4(vec3(0.012),Tint.a);
			grad = 0.5+0.5*cos(a-turn);
		}
		if(kind == 8) { d = abs(r-0.52)-0.025; v = (0.32+0.28*sin(p.y*75.0-turn*3.0))*(1.0-smoothstep(0.45,0.55,r)); }
		if(kind == 9) { d = abs(r-0.51-0.085*cos(6.0*a))-0.024; v = (1.0-smoothstep(0.3,0.56,r))*(0.4+0.26*cos(6.0*a+turn)); }
		if(kind == 10) { p.y+=0.45; d = max(max(abs(p.x)-0.41,p.y-0.16),-p.y-0.04-0.13*cos(15.0*p.x)); }
		if(kind == 11) { d = 2.0; v = (1.0-smoothstep(0.0,0.84,r))*(0.55+0.25*sin(10.0*p.x+turn+sin(11.0*p.y-turn))); }
		v += fxMask(d,aa,glow);
	}
	else
	{
		// Analytic particles in polar sectors. Neighbour sectors keep silhouettes intact across seams.
		float count = kind == 14 || kind == 17 ? 7.0 : 14.0;
		float stepA = 6.283185/count;
		float spin = kind >= 16 ? turn : 0.15*turn;
		float cell = floor((a-spin)/stepA+0.5);
		for(int i=-1;i<=1;i++)
		{
			float k = mod(cell+float(i),count);
			float h = fxHash(k+float(kind)*19.0);
			float radius = 0.12+(0.44+0.31*h)*t;
			if(kind >= 16) radius = 0.64+0.09*sin(turn+9.0*k);
			vec2 q = fxRot(k*stepA+spin)*p - vec2(radius,0.0);
			q = fxRot((kind==12 ? 0.0 : turn+h*6.28))*q;
			float d = max(abs(q.x)-0.043,abs(q.y)-0.043);
			if(kind==12 || kind==19) d = abs(q.x)*0.24+abs(q.y)-0.032;
			if(kind==14) { q.x=abs(q.x)-0.052*(1.0+0.38*cos(turn*5.0)); d=length(q*vec2(1.4,0.86))-0.06; }
			if(kind==15) d = max(abs(q.x)-0.026,abs(q.y)-0.067);
			if(kind==16) d = min(max(abs(q.x)-0.013,abs(q.y)-0.065),max(abs(q.x)-0.065,abs(q.y)-0.013));
			if(kind==17) { q.x=abs(q.x); d=min(length(q-vec2(0.035,-0.024))-0.046, max(abs(q.x)+q.y-0.071,-q.y)); }
			if(kind==18) d=length(q*vec2(0.68,1.32))-0.048;
			if(kind==20) d=length(q)-0.024;
			v += fxMask(d,aa,glow);
		}
		grad = 0.5+0.5*sin(a*3.0+turn);
	}
	return vec4(mix(Tint.rgb,endColor,clamp(grad,0.0,1.0)), Tint.a*min(1.0,v));
}

void main()
{
	if(gRing.gRingParams.y >= 128.0)
	{
		FragClr = fxShade(gRing.gRingParams);
		return;
	}
	const float InnerRadius = gRing.gRingParams.x;
	const float OuterRadius = gRing.gRingParams.y;
	float Sweep = max(gRing.gRingParams.w - gRing.gRingParams.z, 0.0);
	vec2 Point = TexCoord - vec2(0.5);
	float Radius = length(Point);
	float RadialDistance = max(InnerRadius - Radius, Radius - OuterRadius);
	float RadialFeather = max(fwidth(Radius), 0.0005);
	float RadialCoverage = 1.0 - smoothstep(-RadialFeather * 0.5, RadialFeather * 0.5, RadialDistance);
	const float Pi = 3.14159265359;
	float HalfSweep = Sweep * 0.5;
	float MiddleAngle = gRing.gRingParams.z + HalfSweep;
	float Angle = Radius > 0.0 ? atan(Point.y, Point.x) : MiddleAngle;
	float CenteredAngle = mod(Angle - MiddleAngle + Pi, 2.0 * Pi) - Pi;
	float ArcDistance = (abs(CenteredAngle) - HalfSweep) * Radius;
	float ArcFeather = max(max(fwidth(Point.x), fwidth(Point.y)), 0.0005);
	float AngularCoverage = Sweep >= 6.2830 ? 1.0 : 1.0 - smoothstep(-ArcFeather * 0.5, ArcFeather * 0.5, ArcDistance);
	if(Sweep <= 0.0)
		AngularCoverage = 0.0;
	FragClr = vec4(Tint.rgb, Tint.a * RadialCoverage * AngularCoverage);

}
