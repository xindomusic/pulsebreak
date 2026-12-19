"""Generate Kestrel enamel. Vertex RGB is pigment, A is gloss.
UV0 carries part-space coordinates, UV1 carries emissive strength and wear."""
from pathlib import Path
import unreal as u
p=Path(u.Paths.project_dir()).resolve()/'Content/Python/setup_assets.py'
api={'__file__':str(p)}
exec(compile(p.read_text().rsplit('\nmain()',1)[0],str(p),'exec'),api)
lib=u.MaterialEditingLibrary
path='/Game/Materials/M_Kestrel'
if u.EditorAssetLibrary.does_asset_exist(path):
    mat,path=api['_fresh']('M_Kestrel')
else:
    mat=api['TOOLS'].create_asset('M_Kestrel','/Game/Materials',u.Material,u.MaterialFactoryNew())
def node(t,x,y,**args):
    return api['_expr'](mat,getattr(u,'MaterialExpression'+t),x,y,**args)
vertex=node('VertexColor',-1300,-500)
uv=node('TextureCoordinate',-1300,-200)
mask=node('TextureCoordinate',-1300,120,coordinate_index=1)
code=r"""
float2 Q=UV*.82;
""" + api['FBM'].replace('OCT','4') + r"""
float2 slant=float2(UV.x*.083+UV.y*.046,UV.y*2.8-UV.x*.32);
float2 cell=floor(slant);
float dice=frac(sin(dot(cell,float2(67.98,13.26)))*2348.7);
float scratch=smoothstep(.82,1.,dice)*smoothstep(.31,.49,abs(frac(slant.y)-.5));
float detail=1.-smoothstep(.45,1.7,length(fwidth(UV)));
float edge=Mask.y;
float chips=smoothstep(.65,.751,n+.19*edge+.22*scratch);
float grime=lerp(.98,.78+n*.39,detail);
float3 worn=lerp(Paint*grime,float3(.077,.07,.066),chips*detail*.85);
float3 body=worn+(.24*edge+.22*scratch*detail)*(.21+.79*n);
return float4(body,clamp(.61-.39*Gloss+.16*(n-.5)*detail+.14*chips,.2,.74));
"""
shader=api['_custom'](mat,-680,-240,code,['UV','Mask','Paint','Gloss'])
for src,out,k in [(uv,'','UV'),(mask,'','Mask'),(vertex,'','Paint'),(vertex,'A','Gloss')]:
    assert lib.connect_material_expressions(src,out,shader,k)
def prop(src,pin):
    assert lib.connect_material_property(src,'',getattr(u.MaterialProperty,'MP_'+pin))
def channel(src,r=False,g=False,b=False,a=False,y=0):
    c=node('ComponentMask',-340,y,r=r,g=g,b=b,a=a)
    assert lib.connect_material_expressions(src,'',c,'')
    return c
prop(channel(shader,True,True,True,y=-560),'BASE_COLOR')
prop(channel(shader,a=True,y=-340),'ROUGHNESS')
em=api['_custom'](mat,-560,160,'return Paint*(Mask.x+.045);',['Paint','Mask'],u.CustomMaterialOutputType.CMOT_FLOAT3)
for src,k in [(vertex,'Paint'),(mask,'Mask')]:
    assert lib.connect_material_expressions(src,'',em,k)
prop(em,'EMISSIVE_COLOR')
metal=api['_custom'](mat,-490,370,'return saturate(Gloss*1.32-.11);',['Gloss'],u.CustomMaterialOutputType.CMOT_FLOAT1)
assert lib.connect_material_expressions(vertex,'A',metal,'Gloss')
prop(metal,'METALLIC')
lib.recompile_material(mat)
u.EditorAssetLibrary.save_asset(path,False)

# Horizon visible at visor height and behind the close camera.
sky=r"""
float3 d=normalize(WP-Cam);
float h=d.z;
float2 Q=float2(d.x*3.7+d.y*2.4,h*7.+d.x*1.35)+float2(T*.006,T*.002);
""" + api['FBM'].replace('OCT','7') + r"""
float cloud=smoothstep(.39,.72,n);
float light=pow(saturate(.62-.37*d.x+.18*d.y),4.);
float halo=exp(-abs(h-.095)*6.5);
float silver=exp(-abs(n-.53)*30.);
float3 storm=lerp(float3(.004,.013,.034),float3(.172,.252,.395),pow(n,2.2));
float3 fire=lerp(float3(.11,.039,.024),float3(2.35,.48,.095),pow(1.-cloud,.65));
float3 col=lerp(storm,fire,halo*light);
col+=float3(1.,.61,.3)*silver*halo*light*.82;
col+=float3(.17,.31,.47)*exp(-abs(h)*17.)*(.6+.4*n);
col*=1.-.87*smoothstep(.27,.84,h);
col+=Flash*float3(.22,.36,.57)*(.5+2.*cloud);
return col;
"""
if not u.EditorAssetLibrary.does_asset_exist('/Game/Materials/M_KestrelSky'):
    api['TOOLS'].create_asset('M_KestrelSky','/Game/Materials',u.Material,u.MaterialFactoryNew())
api['make_storm_material']('M_KestrelSky',sky,True,True)
