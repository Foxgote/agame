# Tidal Locked — Buildmancing and health

**Design handoff · 23 December 2026** · [Story](story/README.md) · [Movement reference](PHYSICS_BUILD_HANDOFF.md)

**Resume with [equipment slots and armour](#equipment-slots-and-armour).** If a player wants more
protection, what should they give up to get it? Decide how much of a build players can assemble
directly from their investments and whether any part should depend on a roll.

This is a design handoff for a future prototype. It supersedes the earlier Movement, Aim and Body
build prototype. The investment structure, weapon compatibility, shared interactions, health bar and
recovery rules are settled for the next prototype. The equipment model is a working design. The
designer still owns the ability roster, stat benefits and numbers.

## Building a character

**Spend one limited pool of points across Anatomy and Specializations.** A player can invest
entirely in anatomy, focus on one specialization or combine several. Specializations replace Frames.
The budget forces trade-offs between depth in one area and access to combinations across several.

**Brain, Eyes, Arms, Chest, Tummy and Legs** are the six anatomical investments. Chest and Tummy
(abdomen) split the old Body category. The working idea ties Chest to health and aerobic endurance
and Tummy to internal power generation, such as a reactor. Separate stamina and energy bars are
still a possibility.

Each cybernetic can require points in anatomy alone or in both anatomy and a specialization.
Meeting a threshold puts it in the eligible pool. Investing in Arms leaves the player free to choose
what goes on either arm. Keep the benefits of each point separate from the options a threshold unlocks.

**Roles emerge from the build.** For example, two players could invest heavily in Chest and Tummy
to play as tanks. One might invest in Wave to project a force field. The other might use Magnetism
to hold ferromagnetic material in place as a physical shield. Both are sketches. Keep basic movement
responsive for every build.

### Weapons and equipment

**Players build around the properties of one or several weapons.** The gun in hand never filters
which cybernetics a player can see or obtain. Swapping, dropping or picking up a weapon leaves the
installed build intact. Each effect checks the relevant properties when it would trigger.

**Tentative railgun example.** Arms and Magnetism could unlock a passive ability. Any magnetic
projectile the player fires would drag nearby magnetic objects along its path. The projectile’s
speed and mass would influence the strength of the pull. A magnetic railgun round qualifies.
Switch to a gun firing nonmagnetic rounds and those shots have no pull. Fire a magnetic projectile
from a different gun and it works again. The formula is open.

### Cybernetics and modifier chips

**Working model.** Merge modules and cybernetics into one equipment layer. The player installs a
cybernetic in a body slot. An **active** ability responds to player input. A **passive** ability runs
continuously or triggers automatically when its conditions are met. Both can take compatible chips.

Use simple, reusable chip names such as **Reverse**. Let the player work out what the chip can do
in a particular installation. In the railgun sketch, reversing the force would push nearby magnetic
objects away from the projectile. The same operation could reverse a pull activated by hand.

### How the pieces interact

Keep builds quick to assemble and leave room to discover combinations through play. A specialization
can shape an ability. One component can create a condition another recognises. A modifier can make
an action **also count as** another kind of action. Every effect listening for that second kind
should recognise it. Players should be able to tell what counts as what.

Use the same interaction rules for built-in content and mods. One way to avoid writing a special
rule for every combination is to separate triggers, tags and effects.

| Mechanic | Question | Railgun sketch |
| --- | --- | --- |
| Trigger | When does the ability run? | The player fires a projectile. |
| Tags | What qualifies? | A magnetic projectile can affect nearby objects tagged as magnetic. |
| Effect | What happens? | Pull those objects towards the projectile. |
| Chip | Which part of the effect changes? | Reverse flips the direction of the force. |

This lets a new effect reuse a chip by exposing the same operation. Chip order, repeated triggers
and preventing effects from triggering each other indefinitely are still open.

Earlier sketches also fit this structure. Eyes alone could qualify a player for Farsight. Eyes
plus Phase could unlock a way to see through obstructions. Legs plus Rocket could unlock Rocket
Soles. In another sketch, Rocket shapes a healing shot and a modifier adds homing.

### Equipment slots and armour

**Open for the next discussion.** Separate armour and stat-changing accessories would add another
set of items and loot tables to balance. If protection depends on drops, two players with the same
investment might survive very different amounts of damage. A build may be out of reach until the
right item drops.

- **Slots.** Should each body part have fixed capacity, or should investing more points in it
  allow more installations?
- **Armour.** One proposal is to leave separate armour and stat accessories out of the first
  prototype. If armour is a cybernetic, plating might compete with life support for a Chest slot.
- **Selection.** The initial choice was to let players select any eligible cybernetic. The idea
  of rolling for modules reopens this question under the merged model. Should players see the
  full list or a random subset? With rolls, unlocking more options could make it harder to get
  the ability a build depends on.

## Health and injury

**Keep shooting and moving responsive.** Ordinary wounds can reduce how much health a character can
recover. They do not reduce movement speed or gun control. Impacts can still knock someone off balance.
Track overall health, physical stability and each body part’s structural integrity separately.

Use one health bar. Distinguish current HP, empty space that can regenerate and space occupied by
injuries. The player should be able to see how much they can recover without treatment.

| Rules | What happens after a hit |
| --- | --- |
| Arcade | After a delay, ordinary lost health regenerates. |
| Medical | Part of the loss can persist as an injury of a particular type. Natural regeneration stops at the remaining ceiling. The appropriate treatment frees that injury's portion of the bar. |

The injured portion is part of the original loss. Don't subtract it from current HP a second time.
Different injuries can occupy the bar at once. Treating one leaves the others in place. The campaign's
choice of rules, treatment details and timing remain open.

**Regenerable reserve.** Keep some capacity available for natural regeneration even under heavy injury
while the character is conscious. The working figure is the last 10 HP. The amount and whether it
scales with maximum HP remain open. Damage can still take HP to zero.

## Unconsciousness, revival and limb loss

- **At zero HP the character immediately loses consciousness.** They cannot crawl or fire a sidearm.
  Unconsciousness alone is always treatable and revivable. Passive regeneration cannot wake them.
- **Structural destruction is separate.** A character can lose a limb while still conscious. Sufficient
  destruction can make revival impossible. An opponent can deliberately finish a downed character.
  The exact boundary between a recoverable body and an unrecoverable one remains open.
- **Specialised medical expertise can regenerate a lost limb.** The player does not have to find and
  carry the severed part. Restoring consciousness and reconstructing a limb are distinct outcomes.
  The designer has yet to decide how regeneration fits into a build and what a missing limb prevents.

Keep the earlier requirement that the local gore setting affects presentation only. Players need the
same physical outcomes and a clear indication of whether a teammate can be revived under either setting.

## Still for the designer

- Investment cap, how points are acquired, incremental benefits, thresholds and available specializations.
- Slot capacity, selection, armour, chip limits and which upgrades, if any, stay on an individual weapon.
- Injury types, the regenerable reserve, treatment and revival costs, limb function, structural limits
  and reconstruction of augmented limbs.

No additional classes, talent lists, medical tiers or progression systems have been chosen.
