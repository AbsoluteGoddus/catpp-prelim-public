# apex_a7_loc3_agent

APEX A7 error location, three levels of generated code: l0 emits l1, l1 emits
l2 and l2 emits bad_pat; the APEX error points at the user call site with the
whole chain (agent JSON view).
