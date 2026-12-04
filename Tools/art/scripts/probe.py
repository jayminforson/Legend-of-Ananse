import bpy
from bl_ext.user_default.mpfb.services.humanservice import HumanService
for o in list(bpy.data.objects): bpy.data.objects.remove(o)
m = {"gender":1.0,"age":0.6,"muscle":0.55,"weight":0.25,"proportions":0.7,"height":0.35,"cupsize":0.5,"firmness":0.5,"race":{"asian":0.0,"caucasian":0.0,"african":1.0}}
h = HumanService.create_human(macro_detail_dict=m, scale=0.1)
print("VG", [g.name for g in h.vertex_groups])
print("dims", h.dimensions[:], len(h.data.vertices))
