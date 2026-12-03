extends Node2D

const Sim = preload("res://simulation.gd")
const TILE = 32.0
const BLUE = Color("#64a9ec")
const RED = Color("#e27461")
var sim = Sim.new()
var selected = []
var placing = ""
var offset = Vector2(32,90)
var zoom_level = 1.0
var accumulator = 0.0
var paused = false
var speed = 1.0
var hud: Label
var info: Label
var hint: Label
var held = false
var moved = false
var press = Vector2.ZERO
var last = Vector2.ZERO
var group = false
var touch_points = {}
var pinch_distance = 0.0
var suppress_tap = false
var ui: Control

func _ready():
	var layer = CanvasLayer.new()
	add_child(layer)
	ui = Control.new()
	ui.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	ui.mouse_filter = Control.MOUSE_FILTER_IGNORE
	layer.add_child(ui)
	var top = PanelContainer.new()
	ui.add_child(top)
	top.set_anchors_and_offsets_preset(Control.PRESET_TOP_WIDE)
	top.offset_bottom = 58
	var line = HBoxContainer.new()
	top.add_child(line)
	hud = Label.new()
	hud.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	hud.add_theme_font_size_override("font_size",22)
	line.add_child(hud)
	button(line,"Pause",func(): paused = not paused)
	button(line,"Speed",func(): speed = 2.0 if speed==1.0 else 1.0)
	button(line,"Save",func(): message("Saved" if sim.save_game() else "Save failed"))
	button(line,"Load",func(): restore())
	button(line,"New",func(): new_game())
	var bottom = PanelContainer.new()
	ui.add_child(bottom)
	bottom.set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_WIDE)
	bottom.offset_top = -152
	var column = VBoxContainer.new()
	bottom.add_child(column)
	info = Label.new()
	info.add_theme_font_size_override("font_size",19)
	column.add_child(info)
	hint = Label.new()
	hint.text = "Tap a citizen, then a tree or food. Drag to pan; pinch to zoom."
	column.add_child(hint)
	var actions = HBoxContainer.new()
	column.add_child(actions)
	button(actions,"Group",func(): group = not group; message("Group selection ON" if group else "Group selection OFF"))
	button(actions,"Workers",func(): select_kind("villager"))
	button(actions,"Army",func(): select_kind("army"))
	button(actions,"Citizen 50F",func(): train("villager"))
	button(actions,"Warrior",func(): train("warrior"))
	button(actions,"Archer",func(): train("archer"))
	button(actions,"Bronze Age",func(): message("Bronze Age reached!" if sim.advance(0) else "Needs 250 food + 100 gold"))
	var construction = HBoxContainer.new()
	column.add_child(construction)
	button(construction,"House",func(): choose_build("house"))
	button(construction,"Barracks",func(): choose_build("barracks"))
	button(construction,"Farm",func(): choose_build("farm"))
	button(construction,"Tower",func(): choose_build("tower"))
	button(construction,"Cancel",func(): placing=""; selected.clear(); message("Selection cleared"))
	button(construction,"Home",func(): center_on(Vector2(12,12)*TILE))
	button(construction,"Zoom +",func(): change_zoom(1.2,get_viewport_rect().size/2))
	button(construction,"Zoom -",func(): change_zoom(1.0/1.2,get_viewport_rect().size/2))
	center_on(Vector2(12,12)*TILE)

func button(parent,label,action):
	var b = Button.new()
	b.text = label
	b.custom_minimum_size = Vector2(100,42)
	b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	b.add_theme_font_size_override("font_size",18)
	b.pressed.connect(action)
	parent.add_child(b)

func message(s):
	hint.text = s

func new_game():
	sim.reset()
	selected.clear()
	placing = ""
	paused = false
	speed = 1.0
	accumulator = 0.0
	center_on(Vector2(12,12)*TILE)
	message("New River Valley skirmish")

func restore():
	if sim.load_game():
		selected.clear()
		placing = ""
		accumulator = 0.0
		paused = false
		message("Saved skirmish loaded")
	else:
		message("No compatible save")

func center_on(p):
	offset = get_viewport_rect().size/2-p*zoom_level

func change_zoom(factor,anchor):
	var world = (anchor-offset)/zoom_level
	zoom_level = clampf(zoom_level*factor,0.35,2.2)
	offset = anchor-world*zoom_level

func select_kind(kind):
	selected.clear()
	for u in sim.units.values():
		if u.team==0 and (u.kind==kind or (kind=="army" and u.kind!="villager")):
			selected.append(u.id)

func choose_build(kind):
	for id in selected:
		if sim.units.has(id) and sim.units[id].kind=="villager":
			placing = kind
			message("Place "+kind+" on an empty tile. Cost: "+str(Sim.COST[kind]))
			return
	message("Select a citizen first")

func train(kind):
	message("Training "+kind if sim.train(0,kind) else "Needs resources, completed building and population space")

func _process(delta):
	if not paused:
		accumulator += minf(delta,0.25)*speed
		while accumulator>=Sim.STEP:
			sim.tick()
			accumulator -= Sim.STEP
	for id in selected.duplicate():
		if not sim.units.has(id):
			selected.erase(id)
	var r = sim.sides[0]
	hud.text = "  F %d    W %d    S %d    G %d    Pop %d/%d    %s" % [r.food,r.wood,r.stone,r.gold,sim.population(0),sim.capacity(0),"Stone Age" if r.age==0 else "Bronze Age"]
	info.text = "%d selected | %s | %sx speed" % [selected.size(),"Paused" if paused else "Playing",str(speed)]
	if sim.winner!=-1:
		info.text = "VICTORY — enemy town destroyed" if sim.winner==0 else "DEFEAT — your town destroyed"
	queue_redraw()

func _input(event):
	if event is InputEventScreenTouch:
		if event.pressed:
			touch_points[event.index] = event.position
		else:
			touch_points.erase(event.index)
		if touch_points.size()>=2:
			suppress_tap = true
			held = false
			var p = touch_points.values()
			pinch_distance = p[0].distance_to(p[1])
		elif touch_points.is_empty():
			pinch_distance = 0.0
	elif event is InputEventScreenDrag and touch_points.has(event.index):
		touch_points[event.index] = event.position
		if touch_points.size()>=2:
			var p = touch_points.values()
			var dist = p[0].distance_to(p[1])
			if pinch_distance>0 and dist>0:
				change_zoom(dist/pinch_distance,(p[0]+p[1])/2)
			pinch_distance = dist

func _unhandled_input(event):
	if event is InputEventMouseButton:
		if event.button_index==MOUSE_BUTTON_WHEEL_UP and event.pressed:
			change_zoom(1.12,event.position)
		elif event.button_index==MOUSE_BUTTON_WHEEL_DOWN and event.pressed:
			change_zoom(1.0/1.12,event.position)
		elif event.button_index==MOUSE_BUTTON_LEFT:
			if event.pressed:
				if touch_points.size()<2:
					suppress_tap = false
					held = true
					moved = false
					press = event.position
					last = press
			else:
				if held and not moved and not suppress_tap:
					tap(event.position)
				held = false
	elif event is InputEventMouseMotion and held and not suppress_tap:
		if event.position.distance_to(press)>9:
			moved = true
		if moved:
			offset += event.position-last
		last = event.position

func tap(screen):
	var w = (screen-offset)/(TILE*zoom_level)
	var p = Vector2i(w.round())
	if not sim.grid.is_in_boundsv(p):
		return
	if placing!="":
		for id in selected:
			if sim.build(id,placing,p):
				message("Constructing "+placing)
				placing = ""
				return
		message("Cannot build here / insufficient resources")
		return
	var hit = -1
	var best = maxf(0.48,14.0/(TILE*zoom_level))
	for u in sim.units.values():
		var d = u.pos.distance_to(w)
		if d<best:
			hit = u.id
			best = d
	if hit!=-1 and sim.units[hit].team==0:
		if group:
			if hit in selected:
				selected.erase(hit)
			else:
				selected.append(hit)
		else:
			selected = [hit]
		message(sim.units[hit].kind.capitalize()+" selected")
		return
	var building_hit = -1
	for b in sim.buildings.values():
		if b.cell==p:
			building_hit = b.id
			break
	if hit!=-1 or (building_hit!=-1 and sim.buildings[building_hit].team==1):
		var target = hit if hit!=-1 else building_hit
		for id in selected:
			sim.attack(id,target)
		message("Attack order")
	elif building_hit!=-1:
		for id in selected:
			sim.resume_build(id,building_hit)
		message(sim.buildings[building_hit].kind.capitalize())
	elif sim.nodes.has(p):
		var count = 0
		for id in selected:
			if sim.gather(id,p):
				count += 1
		message("%d gathering %s" % [count,sim.nodes[p].kind])
	else:
		var i = 0
		for id in selected:
			var dest = p+Vector2i(i%4,int(i/4.0))
			sim.move(id,dest)
			i += 1
		message("Move order")

func _draw():
	draw_set_transform(offset,0,Vector2.ONE*zoom_level)
	var view = get_viewport_rect().size
	var lo = ((-offset/zoom_level)/TILE).floor()-Vector2(2,2)
	var hi = (((view-offset)/zoom_level)/TILE).ceil()+Vector2(2,2)
	for y in range(maxi(0,int(lo.y)),mini(Sim.SIZE,int(hi.y))):
		for x in range(maxi(0,int(lo.x)),mini(Sim.SIZE,int(hi.x))):
			var p = Vector2(x,y)*TILE
			var c = Color("#738952").darkened(float((x*13+y*17)%7)*0.012)
			if x>=30 and x<34:
				c = Color("#a88a5c") if sim.is_bridge(y) else Color("#426f87")
			draw_rect(Rect2(p-Vector2.ONE*TILE/2,Vector2.ONE*TILE),c)
	for p in sim.nodes:
		if p.x<lo.x or p.x>hi.x or p.y<lo.y or p.y>hi.y:
			continue
		var r = sim.nodes[p]
		var v = Vector2(p)*TILE
		match r.kind:
			"wood":
				draw_ellipse_shadow(v)
				draw_rect(Rect2(v+Vector2(-3,-5),Vector2(6,15)),Color("#695139"))
				draw_circle(v+Vector2(0,-9),12,Color("#2b5638"))
				draw_circle(v+Vector2(-3,-13),8,Color("#487348"))
			"food":
				draw_circle(v,10,Color("#496b35"))
				for d in [Vector2(-4,-2),Vector2(4,1),Vector2(0,5)]:
					draw_circle(v+d,3,Color("#c76545"))
			"gold","stone":
				var c = Color("#d6b358") if r.kind=="gold" else Color("#a6a9a0")
				draw_colored_polygon(PackedVector2Array([v+Vector2(-12,6),v+Vector2(-9,-7),v+Vector2(5,-11),v+Vector2(12,1),v+Vector2(5,10)]),c)
	for b in sim.buildings.values():
		var v = Vector2(b.cell)*TILE
		var c = BLUE if b.team==0 else RED
		draw_ellipse_shadow(v)
		draw_rect(Rect2(v+Vector2(-14,-10),Vector2(28,24)),Color("#c2aa7b"))
		draw_colored_polygon(PackedVector2Array([v+Vector2(-16,-8),v+Vector2(0,-24),v+Vector2(16,-8)]),c)
		draw_rect(Rect2(v+Vector2(-4,1),Vector2(8,13)),Color("#51453a"))
		if b.kind=="town":
			draw_line(v+Vector2(12,-4),v+Vector2(12,-33),Color("#e1d7b9"),2)
			draw_colored_polygon(PackedVector2Array([v+Vector2(12,-33),v+Vector2(26,-28),v+Vector2(12,-23)]),c)
		var letter = {"town":"T","barracks":"B","house":"H","farm":"F","tower":"W"}[b.kind]
		draw_string(ThemeDB.fallback_font,v+Vector2(-5,0),letter,HORIZONTAL_ALIGNMENT_LEFT,-1,14,Color("#171b19"))
		if b.progress<1:
			draw_rect(Rect2(v+Vector2(-16,16),Vector2(32,4)),Color("#34372a"))
			draw_rect(Rect2(v+Vector2(-16,16),Vector2(32*b.progress,4)),Color("#e3c36a"))
		elif b.hp<b.maxhp:
			health(v,b.hp,b.maxhp)
	var ordered = sim.units.values()
	ordered.sort_custom(func(a,b): return a.pos.y<b.pos.y)
	for u in ordered:
		var v = u.pos*TILE
		var c = BLUE if u.team==0 else RED
		draw_ellipse_shadow(v)
		if u.id in selected:
			draw_arc(v+Vector2(0,4),11,0,TAU,24,Color("#f3d77d"),2)
		draw_line(v+Vector2(-3,1),v+Vector2(-5,8),Color("#3b382b"),3)
		draw_line(v+Vector2(3,1),v+Vector2(5,8),Color("#3b382b"),3)
		draw_rect(Rect2(v+Vector2(-5,-9),Vector2(10,13)),c)
		draw_circle(v+Vector2(0,-13),5,Color("#d4b184"))
		if u.kind=="warrior":
			draw_line(v+Vector2(7,5),v+Vector2(7,-16),Color("#d4d4c6"),2)
		elif u.kind=="archer":
			draw_arc(v+Vector2(7,-3),8,-1.2,1.2,12,Color("#d6b17a"),2)
		elif u.cargo>0:
			draw_rect(Rect2(v+Vector2(-9,-4),Vector2(6,7)),Color("#d9c38e"))
		if u.hp<u.maxhp or u.id in selected:
			health(v,u.hp,u.maxhp)
	draw_set_transform(Vector2.ZERO)

func draw_ellipse_shadow(v):
	draw_colored_polygon(PackedVector2Array([v+Vector2(-12,3),v+Vector2(-6,-1),v+Vector2(8,-1),v+Vector2(14,4),v+Vector2(8,8),v+Vector2(-6,8)]),Color(0.1,0.15,0.10,0.35))

func health(v,h,m):
	draw_rect(Rect2(v+Vector2(-12,-24),Vector2(24,3)),Color("#342e29"))
	draw_rect(Rect2(v+Vector2(-12,-24),Vector2(24*maxf(0,h)/m,3)),Color("#83c46b"))
