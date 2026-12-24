# Design: bulk-edit-destinations

- The selection always moves as one block in its current order. Rows that were apart end up together, also with Move up and Move down.
- With a filter on, Select all and Shift+click take only shown rows. Rows selected before the filter stay selected and the bar counts them. Move up and Move down step past the nearest shown row outside the selection. Move to top and bottom mean the whole list. Dragging stays off, as before.
- Private windows are not selectable: they cannot be reordered.
