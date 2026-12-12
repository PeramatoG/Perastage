#include "viewer2dpanel.h"

// Invalidates capture ownership before cancelling transient interaction state.
void Viewer2DPanel::OnCaptureLost(wxMouseCaptureLostEvent &WXUNUSED(event)) {
  m_contextClick.Cancel();
  PersistPendingNavigation();
  ClearDimensionGesture();
  m_mouseCapture.AbandonOnLoss("active-gesture");
  if (m_placementSession.IsActive())
    CancelContinuousPlacement();
  if (!m_selectionPreview.Empty())
    CancelSelectionPreview();
  FinishInteractiveTransformPresentation();
  m_interaction.Cancel(m_placementSession.IsActive());
  m_pendingMagnetSnap.reset();
  ClearCursorWorldPosition();
}
