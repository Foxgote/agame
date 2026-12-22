# Tidal Locked — Buildmancing and health

**Design handoff · 22 December 2026** · [Story](story/README.md) · [Movement reference](PHYSICS_BUILD_HANDOFF.md)

**Resume with weapons and equipment.** When a player changes guns, what happens to the cybernetics they
can choose and the ones they already have installed? Start with [the weapon question](#weapons-and-equipment).

**Locked for the next prototype.** The investment structure, shared interactions, health bar and
recovery rules below replace the earlier Movement, Aim and Body build prototype. These are design
decisions for a future implementation. The designer will fill in abilities, stat benefits and numbers.
Keep suggestions separate from decisions.

## Building a character

**Spend a limited pool of points across anatomy and optional Frame affinities.** A player can invest
entirely in anatomy. A Frame represents an affinity and leaves the rest of the build up to the player.
The budget forces trade-offs between depth in one area and access to combinations across several.

| Part | What it does |
| --- | --- |
| Anatomical investment | Put points into Brain, Eyes, Arms, Body and Legs. These are the working categories. Splitting Body into chest and abdomen is still under consideration. |
| Frame investment | Invest in an affinity to qualify for specialised options. A cybernetic can require both anatomical investment and Frame investment. |
| Cybernetics and modules | Meeting the requirements makes an option available. The player chooses what to install in the relevant body slots. Modules provide abilities. |
| Modifiers | Change how an installed ability behaves. |

Investment categories and equipment slots answer different questions. Investing in Arms doesn't decide
what goes on either arm. Keep the benefits of individual points separate from the cybernetics unlocked
at a threshold. The designer has reserved the per-point effects for later.

### How the pieces interact

The player should be able to assemble a build quickly and keep discovering combinations through play.
A medic or another specialist can emerge from the player's choices. Keep the basic character capable of
responsive movement without requiring a particular investment.

- **Within an ability**, an affinity can shape the ability a module provides, and a modifier can change
  how it works.
- **Across abilities**, one component can create a condition that another recognises. A modifier can
  make an action **also count as** another kind of action. Existing effects that respond to the second
  kind should recognise it without a separate rule for every pairing.

Use the same interaction rules for future content and mods. A player should be able to tell what counts
as what. How to handle repeated triggers and loops is an implementation question.

**The designer’s sketches, for context only.** Eyes alone could qualify a player for Farsight. Eyes
plus a Phase affinity could unlock a different way to see through obstructions. Legs plus Rocket could
unlock Rocket Soles. In another sketch, Rocket shapes a healing shot and a modifier adds homing.
These illustrate the structure. The roster, requirements and effects remain the designer’s to choose.

### Weapons and equipment

Keep three questions distinct when continuing the discussion.

1. **Eligibility.** Does the player meet the investment requirements?
2. **Selection.** Do they choose from the eligible list or receive a roll? Does the equipped weapon
   filter what they see, change what they can obtain, or neither?
3. **Activation.** After installation, what happens when the player swaps, drops or picks up a weapon?

**Open proposal.** Allow selection independently of the held weapon and check compatibility when
the effect is used. This avoids equipping a gun solely to influence a choice. Also decide which
upgrades travel with the character and which stay on a particular weapon.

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

- Investment cap, how points are acquired, incremental benefits, thresholds, available affinities,
  slot counts and modifier limits.
- Weapon compatibility, rolls versus direct selection and the division between equipment and cybernetics.
- Injury types, the regenerable reserve, treatment and revival costs, limb function, structural limits
  and reconstruction of augmented limbs.

The next conversation can start with the weapon question above. No additional classes, talent lists,
medical tiers or progression systems have been chosen.
