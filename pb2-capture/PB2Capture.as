package
{
   import flash.display.DisplayObject;
   import flash.display.MovieClip;
   import flash.display.Sprite;
   import flash.display.Stage;
   import flash.events.Event;
   import flash.events.IOErrorEvent;
   import flash.events.KeyboardEvent;
   import flash.events.MouseEvent;
   import flash.events.SecurityErrorEvent;
   import flash.geom.Point;
   import flash.ui.Keyboard;
   import flash.net.FileReference;
   import flash.text.TextField;
   import flash.text.TextFormat;
   import flash.utils.ByteArray;
   import flash.utils.getTimer;

   // Linked to an empty child symbol. PB2 remains the projector's document class.
   public class PB2Capture extends MovieClip
   {
      include "bin/switchyard_room.asinc"
      private static const MAX_BYTES:uint = 64 * 1024 * 1024;
      private static const BONES:Array = ["toe", "leg1", "leg2", "arm1", "arm2", "body", "head_start", "head_end"];
      private static var installed:Boolean;
      private var host:Stage;
      private var game:Object;
      private var controls:Sprite = new Sprite();
      private var statusField:TextField;
      private var picker:FileReference;
      private var buffer:ByteArray = new ByteArray();
      private var recording:Boolean;
      private var startTime:int;
      private var frame:int;
      private var mouseHeld:Boolean;
      private var captureMap:String;
      private var visibleRounds:Object;

      public function PB2Capture()
      {
         if (stage) install();
         else addEventListener(Event.ADDED_TO_STAGE, install);
      }

      private function install(event:Event = null):void
      {
         removeEventListener(Event.ADDED_TO_STAGE, install);
         if (installed) return;
         installed = true;
         host = stage;
         game = root;
         game.addChild(controls);
         button("Record", 0, 58, startCapture);
         button("Stop", 60, 46, stopCapture);
         button("Save JSONL", 108, 83, saveCapture);
         button("Switchyard", 193, 75, openSwitchyard);
         statusField = label("", 370);
         statusField.x = 270;
         statusField.background = true;
         statusField.backgroundColor = 0x1B2429;
         controls.addChild(statusField);
         controls.addEventListener(MouseEvent.MOUSE_DOWN, blockGameClick);
         controls.addEventListener(MouseEvent.MOUSE_UP, blockGameClick);
         host.addEventListener(Event.EXIT_FRAME, sample, false, -100);
         host.addEventListener(KeyboardEvent.KEY_DOWN, keyboard, true);
         host.addEventListener(KeyboardEvent.KEY_UP, keyboard, true);
         // PB2 sometimes gives the stage itself keyboard focus.
         host.addEventListener(KeyboardEvent.KEY_DOWN, stageKeyboard);
         host.addEventListener(KeyboardEvent.KEY_UP, stageKeyboard);
         host.addEventListener(MouseEvent.MOUSE_DOWN, mouse, true);
         host.addEventListener(MouseEvent.MOUSE_UP, mouse, true);
         host.addEventListener(Event.DEACTIVATE, function(e:Event):void { mouseHeld = false; });
         status("Switchyard: click or press F7 at the menu. F8 hides this bar.");
         CONFIG::smoke {
            host.addEventListener(Event.EXIT_FRAME, probe);
         }
      }

      private function label(text:String, width:int):TextField
      {
         var field:TextField = new TextField();
         field.defaultTextFormat = new TextFormat("_sans", 11, 0xFFFFFF);
         field.text = text;
         field.width = width;
         field.height = 20;
         field.selectable = field.mouseEnabled = false;
         return field;
      }

      private function button(text:String, x:int, width:int, action:Function):void
      {
         var b:Sprite = new Sprite();
         b.name = text;
         b.x = x;
         b.buttonMode = true;
         b.mouseChildren = false;
         b.graphics.beginFill(0x304048);
         b.graphics.drawRect(0, 0, width, 20);
         b.graphics.endFill();
         b.addChild(label(text, width));
         b.addEventListener(MouseEvent.CLICK, function(e:MouseEvent):void { e.stopPropagation(); action(); });
         controls.addChild(b);
      }

      private function blockGameClick(e:MouseEvent):void { e.stopPropagation(); }
      private function status(text:String):void { statusField.text = text; }

      private function openSwitchyard():void
      {
         if (["menu", "campaign", "difch"].indexOf(game.currentLabel) < 0) {
            status("Open the main menu or difficulty screen for Switchyard.");
            return;
         }
         game.CACHED_MAPS["Switchyard"] = new XML(ROOM_XML).children().toXMLString();
         game.LITE_PHYS = true;
         game.FORCE_CUSTOM_MAP = true;
         game.CUR_CUSTOM_MAP = "Switchyard";
         game.gotoAndStop("difch");
         status("Choose a difficulty to enter Switchyard.");
      }

      private function playerIndex():int
      {
         var actors:Array = game["mens"] as Array;
         if (!actors || actors.length == 0) return -1;
         var id:int = int(game["MP_myid"]);
         if (id >= 0 && id < actors.length && actors[id] && actors[id].isplayer) return id;
         for (var i:int = 0; i < actors.length; ++i)
            if (actors[i] && actors[i].isplayer) return i;
         return -1;
      }

      private function startCapture():void
      {
         if (recording || picker) return;
         if (game.currentLabel != "gaming" || playerIndex() < 0 || !game.ax || !game.atox)
         {
            status("Open a playable level, then press Record.");
            return;
         }
         if (buffer.length) { status("Save this take before starting another."); return; }
         startTime = getTimer();
         frame = 0;
         captureMap = String(game.CUR_LOADING);
         visibleRounds = {};
         recording = true;
         append({type:"session", format:"pb2-telemetry-v2", game_version:game.GAME_VERSION_SIMPLE,
            map:captureMap, frame_rate:host.frameRate, lite_physics:game.GET_LITE_PHYS(), blood_effects:game.VIOLENCE, started_at:new Date().toString(),
            units:"PB2 world units and native velocity", flash_start_ms:startTime, sample_phase:"exit_frame"});
         var terrain:Array = [];
         for (var i:int = 0; i < int(game.boxestotal); ++i)
            terrain.push({id:i, x:game.boxx[i], y:game.boxy[i], w:game.boxw[i], h:game.boxh[i], material:game.boxmat[i]});
         append({type:"terrain", boxes:terrain});
         status("Recording player and actors. F8 hides this bar.");
      }

      private function stopCapture():void
      {
         if (!recording) return;
         recording = false;
         status("Stopped at " + frame + " frames. Save JSONL.");
      }

      private function saveCapture():void
      {
         if (!buffer.length || picker) return;
         stopCapture();
         picker = new FileReference();
         picker.addEventListener(Event.COMPLETE, function(e:Event):void {
            picker = null; buffer.clear(); status("Saved " + frame + " frames. Ready for another take.");
         });
         picker.addEventListener(Event.CANCEL, function(e:Event):void {
            picker = null; status("Take kept. Press Save JSONL to retry.");
         });
         picker.addEventListener(IOErrorEvent.IO_ERROR, saveError);
         picker.addEventListener(SecurityErrorEvent.SECURITY_ERROR, saveError);
         buffer.position = 0;
         try { picker.save(buffer, "pb2-" + captureMap.replace(/[^a-zA-Z0-9_-]/g,"_") + "-" + new Date().time + ".jsonl"); }
         catch (error:Error) { picker = null; status("Save failed. " + error.message); }
      }

      private function saveError(e:Event):void { picker = null; status("Save failed. Take kept for retry."); }

      private function atom(index:*):Object
      {
         if (index == null || isNaN(Number(index)) || index < 0 || index >= game.atotal) return null;
         return {id:int(index), x:game.ax[index], y:game.ay[index], vx:game.atox[index], vy:game.atoy[index],
            previous_x:game.lax[index], previous_y:game.lay[index], radius:game.arad[index],
            active:game.aio[index], contact:game.acollided[index] == null ? null : game.acollided[index],
            in_water:game.ainwater[index], blood:game.ablood[index]};
      }

      private function actor(a:Object, id:int):Object
      {
         var atoms:Object = {};
         var gun:Object = a.curwea >= 0 && game.guns ? game.guns[a.curwea] : null;
         for each (var name:String in BONES) atoms[name] = atom(a["b_" + name]);
         return {id:id, is_player:a.isplayer, team:a.team, active:a.io, x:a.x, y:a.y, vx:a.tox, vy:a.toy,
            health:a.hea, max_health:a.hmax, dead:a.dead, dying:a.dying, stability:a.stability, armor:a.armored,
            grounded:a.stand, crouch:a.sit, side:a.side, aim_x:a.tarx, aim_y:a.tary, angle:a.ang,
            weapon:a.curwea, weapon_model:gun ? gun.model : null, move_x:a.act_movex, move_y:a.act_movey, fire:a.act_fire, boost:a.boost,
            in_water:a.inwater, vehicle:a.incar, hunt:a.hunt, bot_action:a.botaction,
            last_hit_limb:a.lastshot, last_hit_by:a.lastshotby, last_hit_weapon:a.lastshotbygun,
            last_hit_flash_ms:a.whenlastshot,
            limb_hp:{head:a.hp_head, body:a.hp_body, legs:a.hp_legs, arms:a.hp_arms},
            broken:{head:a.brk_head, body:a.brk_body, legs:a.brk_legs, arms:a.brk_arms},
            weapon_upgrade:gun ? gun.upg : null, pellet_power:gun ? gun.stat_power : null,
            pellet_count:gun ? gun.stat_count : null, broken_atom_ids:[a.b_brk1, a.b_brk2], atoms:atoms};
      }

      private function sample(e:Event):void
      {
         // The game adds menu and level clips above the timeline as it navigates.
         if (controls.parent != game) game.addChild(controls);
         else if (controls.visible && game.getChildIndex(controls) != game.numChildren - 1)
            game.setChildIndex(controls, game.numChildren - 1);
         if (!recording) return;
         if (game.currentLabel != "gaming" || String(game.CUR_LOADING) != captureMap || !game.mens)
         { stopCapture(); return; }
         var id:int = playerIndex(), actors:Array = [], rounds:Array = [], ended:Array = [];
         var a:Object;
         for (var i:int = 0; i < int(game.playerstotal); ++i)
         {
            a = game.mens[i];
            if (a != null) actors.push(actor(a, i));
         }
         for (i = 0; i < game.puls.length; ++i)
         {
            var p:Object = game.puls[i];
            if (p == null || (!p.visible && !visibleRounds[i])) continue;
            var state:Object = {id:i, x:p.x, y:p.y, prev_x:p.lx, prev_y:p.ly, next_x:p.nx, next_y:p.ny,
               vx:p.spx, vy:p.spy, master:p.master, projectile_class:p.cclass, weapon_model:p.thisis, power:p.power,
               lag:p.lag, frame:p.currentFrame, attached_atom:p.attached, last_hit:p.lastin, last_box:p.lastinbox};
            if (p.visible) { rounds.push(state); visibleRounds[i] = true; }
            else { ended.push(state); delete visibleRounds[i]; }
         }
         append({type:"frame", n:frame, t_ms:getTimer()-startTime, player_id:id, actors:actors,
            projectiles:rounds, ended_projectiles:ended,
            timing:{stage_fps:host.frameRate, fps_delta_ms:game.fps_delta, gspeed:game.GSPEED, gspeed2:game.GSPEED2,
               lite_physics:game.GET_LITE_PHYS(), lite_phase:game.LITE_PHYS_tim, simulation_running:game.system_non_stop, sim_time:game.FUN_TIME_SPEND},
            input:{left:game.key_left, right:game.key_right, up:game.key_up, down:game.key_down,
               fall:game.key_fall, grab:game.key_grab, pick:game.key_pick, grenade:game.key_grenade,
               mouse_down:mouseHeld, stage_x:host.mouseX, stage_y:host.mouseY}});
         ++frame;
         if (buffer.length >= MAX_BYTES || frame >= 18000) stopCapture();
         else if (frame % 30 == 0) status("Recording " + frame + " frames, " + actors.length + " actors.");
      }

      private function stageKeyboard(e:KeyboardEvent):void
      {
         if (e.target == host) keyboard(e);
      }

      private function keyboard(e:KeyboardEvent):void
      {
         if (e.keyCode == Keyboard.F7 || e.keyCode == Keyboard.F8) {
            if (e.type == KeyboardEvent.KEY_UP) {
               if (e.keyCode == Keyboard.F8) controls.visible = !controls.visible;
               else openSwitchyard();
            }
            return;
         }
         if (recording) append({type:"input", device:"keyboard", action:e.type == KeyboardEvent.KEY_DOWN ? "down" : "up",
            t_ms:getTimer()-startTime, frame:frame, key_code:e.keyCode});
      }

      private function mouse(e:MouseEvent):void
      {
         if (e.type == MouseEvent.MOUSE_UP) mouseHeld = false;
         var target:DisplayObject = e.target as DisplayObject;
         if (target && controls.contains(target)) return;
         mouseHeld = e.type == MouseEvent.MOUSE_DOWN;
         if (recording) append({type:"input", device:"mouse", action:mouseHeld ? "down" : "up",
            t_ms:getTimer()-startTime, frame:frame, x:e.stageX, y:e.stageY});
      }

      private function append(row:Object):void
      {
         buffer.position = buffer.length;
         buffer.writeUTFBytes(JSON.stringify(row) + "\n");
      }

      CONFIG::smoke {
         include "smoke_probe.asinc"
      }
   }
}
