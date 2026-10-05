//go:build windows

package ui

import (
	"github.com/tailscale/walk"
	"github.com/tailscale/win"
)

// tabPageCtrlIDBase is the first control ID handed to widgets inside tab
// pages, far above the IDs the form allocates for the rest of the window.
const tabPageCtrlIDBase = 0x4000

// assignTabPageCtrlIDs gives every widget inside tw's pages a control ID.
//
// tailscale/walk moves a TabPage into its TabWidget with a raw SetParent, so
// the form never assigns control IDs to the page's descendants and they all
// keep ID 0. Containers route WM_COMMAND notifications (BN_CLICKED, …) through
// GetDlgItem(id), so with ID 0 every click lands on the same widget, or none:
// OnClicked handlers inside tabs never fire.
func assignTabPageCtrlIDs(tw *walk.TabWidget) {
	id := int32(tabPageCtrlIDBase)
	var visit func(c walk.Container)
	visit = func(c walk.Container) {
		children := c.Children()
		for i := 0; i < children.Len(); i++ {
			child := children.At(i)
			if win.GetWindowLong(child.Handle(), win.GWL_ID) == 0 {
				win.SetWindowLong(child.Handle(), win.GWL_ID, id)
				id++
			}
			if cc, ok := child.(walk.Container); ok {
				visit(cc)
			}
		}
	}
	pages := tw.Pages()
	for i := 0; i < pages.Len(); i++ {
		visit(pages.At(i))
	}
}
