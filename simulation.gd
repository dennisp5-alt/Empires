extends RefCounted

# Authoritative game simulation. No dependency on the renderer or input.
const SIZE = 64
const STEP = 0.1
const LIMIT = 50
const DIRS = [Vector2i(1,0), Vector2i(-1,0), Vector2i(0,1), Vector2i(0,-1)]
const COST = {
	"villager": {"food": 50}, "warrior": {"food": 60, "wood": 20},
	"archer": {"food": 40, "wood": 45},
	"house": {"wood": 50}, "barracks": {"wood": 100, "stone": 25},
	"farm": {"wood": 40}, "tower": {"stone": 100, "wood": 40},
	"bronze": {"food": 250, "gold": 100}
}
var grid = AStarGrid2D.new()
var nodes = {}
var buildings = {}
var units = {}
var sides = []
var next_id = 1
var ticks = 0
var winner = -1
var ai_enabled = true

func _init():
	reset()

func reset():
	nodes.clear()
	buildings.clear()
	units.clear()
	sides = [
		{"food": 200, "wood": 200, "stone": 100, "gold": 0, "age": 0},
		{"food": 200, "wood": 200, "stone": 100, "gold": 0, "age": 0}
	]
	next_id = 1
	ticks = 0
	winner = -1
	grid.clear()
	grid.region = Rect2i(0,0,SIZE,SIZE)
	grid.diagonal_mode = AStarGrid2D.DIAGONAL_MODE_NEVER
	grid.update()
	for y in range(SIZE):
		for x in range(30,34):
			if not is_bridge(y):
				grid.set_point_solid(Vector2i(x,y))
	var rng = RandomNumberGenerator.new()
	rng.seed = 8421
	for origin in [Vector2i(5,5),Vector2i(44,5),Vector2i(5,45),Vector2i(44,45),Vector2i(21,39),Vector2i(38,19)]:
		for i in range(35):
			var p = origin + Vector2i(rng.randi_range(0,9),rng.randi_range(0,9))
			if is_walkable(p):
				add_resource(p,"wood",180)
	for origin in [Vector2i(10,18),Vector2i(53,45),Vector2i(22,24),Vector2i(42,39)]:
		for i in range(5):
			add_resource(origin+Vector2i(i%3,int(i/3.0)),"food",150)
	for origin in [Vector2i(18,9),Vector2i(45,54),Vector2i(18,32),Vector2i(45,31)]:
		for i in range(3):
			add_resource(origin+Vector2i(i,0),"stone",240)
			add_resource(origin+Vector2i(i,3),"gold",240)
	for team in range(2):
		var p = Vector2i(12,12) if team == 0 else Vector2i(51,51)
		for y in range(-2,3):
			for x in range(-2,3):
				var q = p+Vector2i(x,y)
				if nodes.has(q):
					nodes.erase(q)
					grid.set_point_solid(q,false)
		add_building(team,"town",p,true)
		for i in range(5):
			var spawn = nearest_free(p+Vector2i(i-2,2))
			add_unit(team,"villager",spawn)

func is_bridge(y):
	return (y>=19 and y<=21) or (y>=42 and y<=44)

func is_walkable(p):
	return grid.is_in_boundsv(p) and not grid.is_point_solid(p)

func nearest_free(p):
	p = Vector2i(clampi(p.x,0,SIZE-1),clampi(p.y,0,SIZE-1))
	if is_walkable(p):
		return p
	for radius in range(1,8):
		for y in range(-radius,radius+1):
			for x in range(-radius,radius+1):
				var q = p+Vector2i(x,y)
				if is_walkable(q):
					return q
	return Vector2i(-1,-1)

func add_resource(p,kind,amount):
	if is_walkable(p):
		nodes[p] = {"kind":kind,"amount":amount}
		grid.set_point_solid(p)

func new_id():
	var id = next_id
	next_id += 1
	return id

func add_building(team,kind,p,complete):
	var id = new_id()
	var hp = 650 if kind=="town" else 220
	buildings[id] = {"id":id,"team":team,"kind":kind,"cell":p,"hp":hp if complete else 50,
		"maxhp":hp,"progress":1.0 if complete else 0.0,"queue":[],"cool":0.0}
	grid.set_point_solid(p)
	return id

func add_unit(team,kind,p):
	if not is_walkable(p):
		return -1
	var id = new_id()
	var hp = 55 if kind=="villager" else (105 if kind=="warrior" else 70)
	units[id] = {"id":id,"team":team,"kind":kind,"pos":Vector2(p),"hp":hp,"maxhp":hp,
		"path":[],"mode":"idle","target":-1,"resource":Vector2i(-1,-1),"cargo":0,"cargo_kind":"","cool":0.0}
	return id

func cell(u):
	return Vector2i(u.pos.round())

func path_to(u,p):
	if not is_walkable(p):
		return false
	var start = cell(u)
	if not is_walkable(start):
		return false
	var path = grid.get_id_path(start,p)
	if path.is_empty():
		return false
	u.path = []
	for i in range(1,path.size()):
		u.path.append(Vector2(path[i]))
	return true

func approach(u,p):
	if not is_walkable(cell(u)):
		return false
	var best = []
	var found = false
	for d in DIRS:
		var q = p+d
		if is_walkable(q):
			var route = grid.get_id_path(cell(u),q)
			if not route.is_empty() and (not found or route.size()<best.size()):
				best = route
				found = true
	if not found:
		return false
	u.path = []
	for i in range(1,best.size()):
		u.path.append(Vector2(best[i]))
	return true

func move(id,p):
	if not units.has(id):
		return false
	var u = units[id]
	if not path_to(u,nearest_free(p)):
		return false
	u.mode = "move"
	u.target = -1
	return true

func gather(id,p):
	if not units.has(id) or not nodes.has(p):
		return false
	var u = units[id]
	if u.kind!="villager":
		return false
	if u.cargo>0 and u.cargo_kind!=nodes[p].kind:
		return false
	if not approach(u,p):
		return false
	u.mode = "gather"
	u.resource = p
	return true

func town(team):
	for b in buildings.values():
		if b.team==team and b.kind=="town" and b.progress>=1:
			return b
	return {}

func population(team):
	var count = 0
	for u in units.values():
		if u.team==team:
			count += 1
	for b in buildings.values():
		if b.team==team:
			count += b.queue.size()
	return count

func capacity(team):
	var n = 10
	for b in buildings.values():
		if b.team==team and b.kind=="house" and b.progress>=1:
			n += 5
	return mini(n,LIMIT)

func can_pay(team,kind):
	if not COST.has(kind):
		return false
	for k in COST[kind]:
		if sides[team][k]<COST[kind][k]:
			return false
	return true

func pay(team,kind):
	if not can_pay(team,kind):
		return false
	for k in COST[kind]:
		sides[team][k] -= COST[kind][k]
	return true

func build(id,kind,p):
	if not units.has(id) or not is_walkable(p) or not kind in ["house","barracks","farm","tower"]:
		return false
	var u = units[id]
	if u.kind!="villager" or (kind=="tower" and sides[u.team].age==0):
		return false
	for other in units.values():
		if cell(other)==p:
			return false
	if not can_pay(u.team,kind) or not approach(u,p):
		return false
	pay(u.team,kind)
	u.target = add_building(u.team,kind,p,false)
	u.mode = "build"
	return true

func resume_build(id,target):
	if not units.has(id) or not buildings.has(target):
		return false
	var u = units[id]
	var b = buildings[target]
	if u.kind!="villager" or u.team!=b.team or b.progress>=1 or not approach(u,b.cell):
		return false
	u.target = target
	u.mode = "build"
	return true

func train(team,kind):
	if not kind in ["villager","warrior","archer"] or population(team)>=capacity(team):
		return false
	if kind=="archer" and sides[team].age==0:
		return false
	var source_kind = "town" if kind=="villager" else "barracks"
	for b in buildings.values():
		if b.team==team and b.kind==source_kind and b.progress>=1 and b.queue.size()<4:
			if pay(team,kind):
				b.queue.append({"kind":kind,"remaining":6.0 if kind=="villager" else 8.0})
				return true
	return false

func advance(team):
	if sides[team].age!=0 or town(team).is_empty() or not pay(team,"bronze"):
		return false
	sides[team].age = 1
	return true

func attack(id,target):
	if not units.has(id):
		return false
	var u = units[id]
	var enemy = units.get(target,buildings.get(target,{}))
	if enemy.is_empty() or enemy.team==u.team:
		return false
	u.mode = "attack"
	u.target = target
	u.path = []
	u.cool = 0.0
	return true

func closest_resource(u,kind):
	var best = Vector2i(-1,-1)
	var distance = INF
	for p in nodes:
		if nodes[p].kind==kind and Vector2(p).distance_squared_to(u.pos)<distance:
			best = p
			distance = Vector2(p).distance_squared_to(u.pos)
	return best

func return_cargo(u):
	var base = town(u.team)
	if not base.is_empty() and approach(u,base.cell):
		u.mode = "return"
	else:
		u.mode = "idle"

func tick():
	if winner!=-1:
		return
	ticks += 1
	for id in units.keys():
		if not units.has(id):
			continue
		var u = units[id]
		u.cool = maxf(0,u.cool-STEP)
		if u.mode=="attack":
			var enemy = units.get(u.target,buildings.get(u.target,{}))
			if enemy.is_empty():
				u.mode = "idle"
				u.path = []
			else:
				var ep = enemy.get("pos",Vector2(enemy.get("cell",Vector2i.ZERO)))
				var reach = 4.2 if u.kind=="archer" else 1.45
				if u.pos.distance_to(ep)<=reach:
					u.path = []
					if u.cool<=0:
						enemy.hp -= 13 if u.kind=="warrior" else (9 if u.kind=="archer" else 4)
						u.cool = 0.9
						if enemy.hp<=0:
							remove_entity(u.target)
							u.mode = "idle"
				elif u.path.is_empty() or ticks%10==0:
					if buildings.has(u.target):
						approach(u,enemy.cell)
					else:
						path_to(u,cell(enemy))
		if not u.path.is_empty():
			var speed = 3.0 if u.kind=="villager" else 3.5
			var next = u.path[0]
			if not is_walkable(Vector2i(next)):
				u.path = []
				u.mode = "idle"
				continue
			u.pos = u.pos.move_toward(next,speed*STEP)
			if u.pos.distance_to(next)<0.001:
				u.path.pop_front()
			continue
		match u.mode:
			"move":
				u.mode = "idle"
			"gather":
				var p = u.resource
				if not nodes.has(p) or u.pos.distance_to(Vector2(p))>1.5:
					if u.cargo>0:
						return_cargo(u)
					else:
						u.mode = "idle"
					continue
				if u.cool<=0:
					var resource = nodes[p]
					var amount = mini(5,resource.amount)
					resource.amount -= amount
					u.cargo += amount
					u.cargo_kind = resource.kind
					u.cool = 0.5
					if resource.amount<=0:
						nodes.erase(p)
						grid.set_point_solid(p,false)
					if u.cargo>=20 or not nodes.has(p):
						return_cargo(u)
			"return":
				var base = town(u.team)
				if not base.is_empty() and u.pos.distance_to(Vector2(base.cell))<=1.5:
					var kind = u.cargo_kind
					if u.cargo>0:
						sides[u.team][kind] += u.cargo
						u.cargo = 0
					var p = u.resource if nodes.has(u.resource) else closest_resource(u,kind)
					if not gather(id,p):
						u.mode = "idle"
				else:
					u.mode = "idle"
			"build":
				if not buildings.has(u.target):
					u.mode = "idle"
					continue
				var b = buildings[u.target]
				if u.pos.distance_to(Vector2(b.cell))<=1.5:
					b.progress = minf(1,b.progress+STEP/8)
					b.hp = maxf(b.hp,b.maxhp*b.progress)
					if b.progress>=1:
						if b.kind=="farm":
							# Farms supply a nearby renewable-style food patch (finite in this build).
							for d in DIRS:
								if is_walkable(b.cell+d):
									add_resource(b.cell+d,"food",600)
									break
						u.mode = "idle"
				else:
					u.mode = "idle"
	for b in buildings.values():
		if b.progress<1:
			continue
		if not b.queue.is_empty():
			var item = b.queue[0]
			item.remaining -= STEP
			if item.remaining<=0:
				var p = nearest_free(b.cell+Vector2i(0,1))
				if add_unit(b.team,item.kind,p)!=-1:
					b.queue.pop_front()
		if b.kind=="tower":
			b.cool = maxf(0,b.cool-STEP)
			if b.cool<=0:
				for u in units.values():
					if u.team!=b.team and u.pos.distance_to(Vector2(b.cell))<=5:
						u.hp -= 12
						b.cool = 1.0
						if u.hp<=0:
							remove_entity(u.id)
						break
	if ai_enabled and ticks%20==0:
		ai_turn(1)

func remove_entity(id):
	if units.has(id):
		units.erase(id)
	elif buildings.has(id):
		var b = buildings[id]
		grid.set_point_solid(b.cell,false)
		buildings.erase(id)
		if b.kind=="town":
			winner = 1-b.team

func ai_turn(team):
	var base = town(team)
	if base.is_empty():
		return
	var workers = []
	var troops = []
	for u in units.values():
		if u.team!=team:
			continue
		if u.kind=="villager":
			workers.append(u)
		else:
			troops.append(u)
	var has_barracks = false
	for b in buildings.values():
		if b.team==team and b.kind=="barracks":
			has_barracks = true
	var desired = ""
	if not has_barracks and can_pay(team,"barracks"):
		desired = "barracks"
	elif population(team)>=capacity(team)-1 and capacity(team)<LIMIT and can_pay(team,"house"):
		desired = "house"
	if desired!="":
		for u in workers:
			if u.mode!="build":
				var done = false
				for d in [Vector2i(3,0),Vector2i(-3,0),Vector2i(0,3),Vector2i(0,-3),Vector2i(4,2),Vector2i(-4,-2)]:
					if build(u.id,desired,base.cell+d):
						done = true
						break
				if done:
					break
	for i in range(workers.size()):
		var u = workers[i]
		if u.mode=="idle":
			var kind = ["food","wood","food","gold","stone"][i%5]
			if u.cargo>0:
				return_cargo(u)
			else:
				gather(u.id,closest_resource(u,kind))
	if workers.size()<8:
		train(team,"villager")
	if has_barracks and troops.size()<16:
		train(team,"archer" if sides[team].age==1 and troops.size()%3==0 else "warrior")
	advance(team)
	var enemy = town(1-team)
	if troops.size()>=5 and not enemy.is_empty():
		for u in troops:
			if u.mode!="attack":
				attack(u.id,enemy.id)

func save_game(path="user://skirmish.save"):
	var f = FileAccess.open(path,FileAccess.WRITE)
	if f==null:
		return false
	f.store_var({"version":1,"nodes":nodes,"buildings":buildings,"units":units,"sides":sides,"ticks":ticks,"next_id":next_id,"winner":winner})
	return true

func load_game(path="user://skirmish.save"):
	if not FileAccess.file_exists(path):
		return false
	var f = FileAccess.open(path,FileAccess.READ)
	if f==null:
		return false
	var data = f.get_var(false)
	if not data is Dictionary or data.get("version",0)!=1:
		return false
	reset()
	nodes = data.nodes
	buildings = data.buildings
	units = data.units
	sides = data.sides
	ticks = data.ticks
	next_id = data.next_id
	winner = data.winner
	grid.clear()
	grid.region = Rect2i(0,0,SIZE,SIZE)
	grid.diagonal_mode = AStarGrid2D.DIAGONAL_MODE_NEVER
	grid.update()
	for y in range(SIZE):
		if not is_bridge(y):
			for x in range(30,34):
				grid.set_point_solid(Vector2i(x,y))
	for p in nodes:
		grid.set_point_solid(p)
	for b in buildings.values():
		grid.set_point_solid(b.cell)
	return true
