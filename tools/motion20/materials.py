"""Unreal editor script. Build time-driven energy and impact materials."""
from pathlib import Path
import unreal
root=Path(unreal.Paths.project_dir()).resolve().parent
p=root/'unreal/Content/Python/setup_assets.py'
api={'__file__':str(p)}
exec(compile(p.read_text().rsplit('\nmain()',1)[0],str(p),'exec'),api)
mel=unreal.MaterialEditingLibrary
node=api['_expr']
def fx(name,code,smoke=False):
    mat,path=api['_fresh'](name)
    mat.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT if smoke else unreal.BlendMode.BLEND_ADDITIVE)
    mat.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('two_sided',True)
    uv=node(mat,unreal.MaterialExpressionTextureCoordinate,-800,-300)
    param=api['_vec4'](mat,'Control',unreal.LinearColor(0,1,1,1),-960,0)
    shader=api['_custom'](mat,-420,0,code,['UV','Ctrl'])
    for source,pin in [(uv,'UV'),(param,'Ctrl')]:
        assert mel.connect_material_expressions(source,'',shader,pin)
    for rgb,pin in [(True,unreal.MaterialProperty.MP_EMISSIVE_COLOR),(False,unreal.MaterialProperty.MP_OPACITY)]:
        mask=node(mat,unreal.MaterialExpressionComponentMask,-160,0 if rgb else 200,r=rgb,g=rgb,b=rgb,a=not rgb)
        mel.connect_material_expressions(shader,'',mask,'')
        mel.connect_material_property(mask,'',pin)
    mel.recompile_material(mat)
    unreal.EditorAssetLibrary.save_asset(path,False)
    unreal.log('MOTION_MATERIAL '+path)
if not unreal.EditorAssetLibrary.does_asset_exist("/Game/Materials/M_Corona"):
    fx('M_Corona',r"""
float t=Ctrl.x, live=Ctrl.y, span=Ctrl.z, alpha=Ctrl.w;
float x=UV.x*span, y=2*UV.y-1, d=abs(y);
float gate=saturate((1-d)*10.);
float rails=1-smoothstep(.009,.026,abs(d-.51));
float chevrons=smoothstep(.77,.87,frac(x*.004-t*2.4+d*.36));
float ramp=saturate(t);
float3 red=float3(1.,.028,.006),gold=float3(1.,.33,.023);
float3 warning=red*(.16*gate+.48*rails+exp(-d*10)*.43)
    +gold*(rails*.6+chevrons*.56*step(d,.51)+exp(-d*125)*2.2);
float q=x*.013-t*18.;
float wave=sin(q+sin(x*.057-t*29.))*sin(q*.62+t*11.);
float core=abs(y-.027*wave);
float strand=abs(d-.125-.063*wave);
float flare=.89+.11*sin(x*.026-t*45.);
float3 active=red*(.28*rails+1.58*exp(-d*4.9)+.07)*gate
    +gold*flare*(exp(-core*10.)*2.5+exp(-strand*92.)*.94)
    +float3(1,.93,.63)*exp(-core*38.)*5.6;
return float4(lerp(warning*(.58+.52*ramp),active,live)*alpha,1);
""")
if not unreal.EditorAssetLibrary.does_asset_exist("/Game/Materials/M_Cinder"):
    fx('M_Cinder',r"""
float p=Ctrl.x;
float2 u=UV*2.-1.;
float2 Q=u*(2.75-1.23*p)+float2(Ctrl.y,p*2.4);
""" + api['FBM'].replace('OCT','5') + r"""
float radius=length(u);
float density=1.-smoothstep(.44,.95,radius+.81*(n-.5));
float ash=smoothstep(.22,.74,n);
float opacity=density*(1.-smoothstep(.38,1.,p))*saturate(.62+n);
float temp=saturate(1.26-2.42*p-.67*radius+(n-.5)*1.66);
float3 cloud=lerp(float3(.012,.017,.029),float3(.19,.20,.23),ash)*(.89-u.y*.36);
float3 heat=float3(1.,.069,.006)*temp*temp*2.8+float3(1.,.66,.16)*pow(temp,6.)*4.3;
if (Ctrl.z > .5) heat=heat.bgr*float3(.52,1.46,1.);
return float4(cloud+heat,opacity*Ctrl.w);
""",True)
fx('M_Updraft',r"""
float x=UV.x, y=2*UV.y-1, t=Ctrl.x;
float wobble=sin(41*x-32*t)*.042+sin(21*x-42*t)*.046;
float d=abs(y+x*wobble)/(.72-.54*x);
float plume=exp(-d*d*2.5)*pow(1.-x,1.64);
float diamonds=.69+.31*cos(28.*x-9*t);
float3 core=float3(.25,.89,1.0)*exp(-d*d*12.)*(4.6*diamonds);
float3 ion=float3(.007,.41,1.)*(2.6+.6*sin(17*x-36*t));
return float4((core+ion)*plume*Ctrl.y,1);
""")
exec(compile((root/'tools/motion20/import_fx.py').read_text(),'import_fx.py','exec'))
