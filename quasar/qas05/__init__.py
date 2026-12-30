"""QAS-05 host-side workload intelligence; advisory unless a safe adapter exists."""
from .analyzer import analyze_workload, classify_workload
from .controller import AdaptivePerformanceController
__all__ = ["analyze_workload", "classify_workload", "AdaptivePerformanceController"]
