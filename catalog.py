# Extract the recipe references (never copy game assets) from the local V2 scan.
import csv,json,pathlib,sys
folder=pathlib.Path('.dev-workflow/zx1-auto-integration/分类规则V2')
source=folder/'classify.py'
ctx={'__file__':str(source)}
exec(compile(source.read_text(encoding='utf-8').split('old={r[')[0],str(source),'exec'),ctx)
def load(name):
 with (folder/name).open(encoding='utf-8-sig') as f:return list(csv.DictReader(f))
items=load('全量分类.csv')
assert set(ctx['W'])=={x['武器键'] for x in items}
def quote(x):return json.dumps(x,ensure_ascii=False)
def ref(x):
 if not x:return '{}'
 name,id=x.split(':')
 return '{'+quote(name)+',0x'+id+'}'
recipes=set(ctx['spec'])|{x['配方标签'] for x in load('配方引用.csv')}
recipes.update(['Tesla Cannon','Tesla Baton','Laser Garand','G11 Space Magic','Plasma Jezail','M72 Gauss Rifle','Micro Sledge','Improvised Mace','Improvised War Club','Synth Blade','Industrial Gauntlet','R5A Minigun','Lewis Gun','Lever Action Rifle','Lever Action Shotgun','VICE Gauss Rifle','Combat Knife','Deathclaw Gauntlet'])
lines=['// Horizon 1.9.4d + ZX-1 Data Expansion 1.2, local FormIDs.','static const std::map<std::string, Recipe> recipes{']
for label in sorted(recipes):
 a=ctx['lookup'](label)
 fields=[str(a['Category']),ref(a.get('WeaponPerk'))]
 for j in '123':
  fields.extend([ref(a.get('Comp'+j)),str(a.get('CompCount'+j,0))])
 lines.append('    {'+quote(label)+', {'+', '.join(fields)+'}},')
lines.extend(['};','static const std::map<std::string, std::string> profiles{'])
for x in sorted(items,key=lambda x:x['武器键']):
 if x['结论']=='保留声明' or x['用途疑点']=='不可玩标志':continue
 rule=x['配方标签']
 if x['用途疑点']:rule='!'+x['用途疑点']
 if not rule:rule={'FlareGun':'Combat Pistol','PipeSyringer':'Combat Rifle','DLC04_AcidSoaker':'Combat Pistol'}[x['编辑器ID']]
 lines.append('    {'+quote(x['武器键'])+', '+quote(rule)+'},')
lines.append('};')
pathlib.Path(__file__).with_name('src').mkdir(exist_ok=True)
pathlib.Path(__file__).with_name('src').joinpath('Catalog.inc').write_text('\n'.join(lines)+'\n',encoding='utf-8')
print('Recipes',len(recipes),'profile',len(items))
