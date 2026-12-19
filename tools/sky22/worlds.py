"""Build three lit, machined deck materials and the animated orbit beneath."""
from pathlib import Path
import unreal as u
p=Path(u.Paths.project_dir()).resolve()/'Content/Python/setup_assets.py'
api={'__file__':str(p)}
exec(compile(p.read_text().rsplit('\nmain()',1)[0],str(p),'exec'),api)
lib=u.MaterialEditingLibrary
code=r"""
float2 p=WP.xy, a=abs(p);
float r=length(p);
float theme=THEME;
float3 ice=float3(.065,.50,.9), fire=float3(1.,.163,.011), ion=float3(.41,.13,.93);
float3 tint=theme==0?ice:theme==1?fire:ion;
float3 hull=theme==0?float3(.057,.105,.151):theme==1?float3(.137,.073,.048):float3(.066,.053,.115);
float2 g=p;
if(theme==1) g=float2(p.x+p.y,p.x-p.y)*.7071;
if(theme==2) g=float2(r,atan2(p.x,p.y)*305.57749);
float2 b=abs(frac(g/float2(320,240))-.5)*float2(320,240);
float seam=min(min(b.x,b.y),b.x+b.y-18.);
float bevel=smoothstep(-.6,2.2,seam);
float rivet=length(b-19.);
float plate=(.39+.61*bevel)*(1.+.44*exp(-abs(seam-4.)*.5))*(.45+.55*smoothstep(3.,5.,rivet));
float2 id=floor(g/float2(320,240));
plate*=.86+.24*frac(sin(dot(id,float2(9.23,28.76)))*235.3);
float slot=theme==0?min(abs(a.x-803.)-48.,abs(a.x-1710.)-102.):
    theme==1?min(abs(abs(g.x)-1030.),abs(abs(g.y)-1030.))-92.:
    min(abs(r-816.)-66.,abs(r-1640.)-105.);
float along=theme==0?p.y:theme==1?(abs(abs(g.x)-1030.)<abs(abs(g.y)-1030.)?g.y:g.x):g.y;
float strut=smoothstep(.05,.095,abs(frac(along/120.)-.5));
float grill=smoothstep(.07,.26,abs(frac(along/31.)-.5));
float weld=exp(-abs(slot-31.)*.36);
float trim=(.27+1.6*step(.83,frac(along/185.)))*exp(-abs(slot-15.)*.28);
float3 paint=lerp(hull*plate,float3(.005,.007,.014),1.-smoothstep(-3.,6.,slot));
paint+=weld*.17;
float wash=exp(-abs(slot)*.013);
float3 hot=tint*(wash*.032+trim*.83);
float2 Q=p*.004+float2(.0,T*.08);
""" + api['FBM'].replace('OCT','5') + r"""
float energy=.55+.45*sin(along*.007+T*1.6+n*4.);
float3 source=theme==1?lerp(fire*.33,float3(1.8,.65,.057),n*n*2.):
    tint*(.21+n*.55)+float3(.33,.52,.63)*exp(-abs(slot+46.+26.*sin(n*13.+T))*.28);
hot+=source*(.5+energy*.6)*strut*(.16+.84*grill)*(1.-smoothstep(-9.,0.,slot));
float mark=theme==0?abs(a.x-482.):theme==1?abs(a.y-1820.):abs(r-575.);
paint+=float3(.18,.194,.17)*step(mark,18.)*step(.42,frac((along+mark)*.013));
if(theme==3){
  float2 s=p*.00032;
  float2 star=s*15.;
  float pin=length(frac(star)-.5);
  float rank=frac(sin(dot(floor(star),float2(64.,127.)))*203.91);
  float d=length(s-float2(-1.9,2.2))-3.23;
  float3 cosmos=float3(.007,.009,.022)+float3(.106,.04,.19)*pow(n,3.);
  cosmos+=step(.74,rank)*exp(-pin*24.)*2.1;
  float3 planet=lerp(float3(.004,.028,.097),float3(.176,.45,.69),smoothstep(.26,.81,n));
  planet*=.18+.82*exp(-abs(d)*3.);
  hot=lerp(planet,cosmos,smoothstep(-.005,.005,d))+float3(.08,.47,1.)*(exp(-abs(d)*12.)*.5+exp(-abs(d)*140.)*2.);
  paint=0.;
}
return OUTPUT;
"""
for i,name in enumerate(['Skyport','Solar','Tempest','OrbitVista']):
    path='/Game/Materials/M_'+name
    if u.EditorAssetLibrary.does_asset_exist(path):
        m,path=api['_fresh']('M_'+name)
    else:
        m=api['TOOLS'].create_asset('M_'+name,'/Game/Materials',u.Material,u.MaterialFactoryNew())
    def node(t,x,y,**kwargs):
        return api['_expr'](m,getattr(u,'MaterialExpression'+t),x,y,**kwargs)
    wp=node('WorldPosition',-900,-120)
    t=node('Time',-900,130)
    for j,(out,pin) in enumerate([('hot','EMISSIVE_COLOR'),('paint','BASE_COLOR')]):
        shader=api['_custom'](m,-420,220*j,code.replace('THEME',str(i)).replace('OUTPUT',out),['WP','T'],u.CustomMaterialOutputType.CMOT_FLOAT3)
        for src,label in [(wp,'WP'),(t,'T')]:
            assert lib.connect_material_expressions(src,'',shader,label)
        assert lib.connect_material_property(shader,'',getattr(u.MaterialProperty,'MP_'+pin))
    if i==3:
        m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
    else:
        normal=node('TextureSample',-540,520)
        normal.texture=u.EditorAssetLibrary.load_asset('/Game/Imported/Deck/deck_normal')
        normal.sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL
        uv=node('TextureCoordinate',-890,520,u_tiling=6.,v_tiling=6.)
        lib.connect_material_expressions(uv,'',normal,'UVs')
        lib.connect_material_property(normal,'RGB',u.MaterialProperty.MP_NORMAL)
        for k,(v,pin) in enumerate([(.56,'ROUGHNESS'),(.32,'METALLIC')]):
            lib.connect_material_property(node('Constant',-310,420+k*90,r=v),'',getattr(u.MaterialProperty,'MP_'+pin))
    lib.recompile_material(m)
    u.EditorAssetLibrary.save_asset(path,False)
