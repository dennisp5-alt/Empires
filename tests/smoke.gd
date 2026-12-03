extends SceneTree
const Sim = preload("res://simulation.gd")
var failed = false
func check(ok,label):
	if not ok:
		failed = true
		push_error(label)
func _initialize():
	var s = Sim.new()
	s.ai_enabled = false
	check(s.units.size()==10,"Starting citizens")
	check(s.buildings.size()==2,"Starting towns")
	var id = s.units.keys()[0]
	var u = s.units[id]
	var p = s.closest_resource(u,"wood")
	check(s.gather(id,p),"Gather order")
	for i in range(600):
		s.tick()
	check(s.sides[0].wood>200,"Gather and deposit")
	check(s.train(0,"villager"),"Queue citizen")
	for i in range(80):
		s.tick()
	check(s.population(0)==6,"Citizen trained")
	check(s.build(id,"house",Vector2i(15,12)),"Place house")
	for i in range(200):
		s.tick()
	check(s.capacity(0)==15,"Construction completed")
	check(s.grid.get_id_path(Vector2i(12,13),Vector2i(51,50)).size()>0,"Cross river")
	s.sides[0].food = 300
	s.sides[0].gold = 100
	check(s.advance(0),"Advance age")
	check(s.save_game("user://test.save"),"Save")
	var t = Sim.new()
	check(t.load_game("user://test.save"),"Load")
	check(t.sides[0].age==1 and t.units.size()==s.units.size(),"Save round trip")
	for i in range(10):
		var match_sim = Sim.new()
		for step in range(1800):
			if step%20==0:
				match_sim.ai_turn(0)
			match_sim.tick()
		for side in match_sim.sides:
			for k in ["food","wood","stone","gold"]:
				check(side[k]>=0,"Nonnegative economy")
		for unit in match_sim.units.values():
			check(unit.hp>0,"Living unit health")
			check(match_sim.grid.is_in_boundsv(match_sim.cell(unit)),"Unit within world")
	print("Empires smoke tests complete; failed=",failed)
	quit(1 if failed else 0)
