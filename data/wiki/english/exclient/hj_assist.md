## What this controls

On unfreeze, you can leave pause, switch Tee or close chat automatically.

## In game

Natural thawing and hammer hits both count. The wake-up popup and leaving spectator mode on both connections require another player’s hammer.

## How to tune it

| Toggle | Action |
| --- | --- |
| Auto unspec on unfreeze | Sends /pause once when your active Tee thaws while paused |
| Auto unspec both tees when either is hammered awake | Either main or dummy getting hammered awake pulls both connections out of spectator mode |
| Auto switch to the tee that got unfrozen | With both frozen, when the other thaws while yours still is, control switches to the unfrozen Tee |
| Automatically close the current chat after waking from freeze | With the chat box open, the draft is saved first, then it closes; "Save unsent chat draft" is on by default, so you can continue next time |
| Show wake-up popup on the other tee | A popup appears next to the other Tee, randomly on the left or right, gone after two seconds |
| Auto team lock | After joining a lockable team, sends /lock 1 once "Lock delay" (default 5 seconds) has passed; only the team of the Tee you control is locked |

The card also has "Fade spectators in water": when a spectator ghost Tee falls into a death or freeze tile, it drops to "Spectator opacity" (default 40%), so living players are easier to see in water.

## Watch out

“Show dummy distance link” works independently. The link and both droplets disappear when both tees are frozen and return as soon as either tee wakes up.

Line connects the two tees; Droplet adds a drop at each end pointing towards the other tee. They sharpen as the tees move apart, round off as they approach, and shrink away within hammer reach. Green means a hook from the controlled tee can reach the edge of the other tee by distance alone, even through a wall. If either tee is solo, the link keeps its normal color.

- Turn on one item at a time. With everything on, it is hard to tell which action interrupted you.
- Auto switching changes which Tee you control; while playing the dummy, this is easy to misread as stuck input.
- Lock delay 0 locks the team the moment you join, leaving teammates no time to join; too long and the lock may land only after the situation has changed.

## Related

- [Water hammer highlight](ex:water_hammer)
- [Solo split](ex:solo_split)
